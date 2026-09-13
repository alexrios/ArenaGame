// ArenaFramework

#include "ArenaBotController.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Attributes/ArenaAmmoSet.h"
#include "Attributes/ArenaHealthSet.h"
#include "Data/ArenaItemDefinition.h"
#include "Data/ArenaWeaponDefinition.h"
#include "EngineUtils.h"
#include "Items/ArenaPickupSpawner.h"
#include "Modes/ArenaFlag.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"
#include "TimerManager.h"
#include "Weapons/ArenaGA_Fire.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponDefaults.h"

namespace
{
	// Per-skill tuning (ai_dmq3.c characteristics, tiers 1-5).
	constexpr float ReactionByShill[5] = { 0.9f, 0.6f, 0.4f, 0.25f, 0.12f };
	constexpr float AimErrorBySkill[5] = { 6.0f, 4.0f, 2.5f, 1.2f, 0.4f };
	constexpr float TurnSpeedBySkill[5] = { 120.0f, 180.0f, 240.0f, 320.0f, 420.0f };

	constexpr float SightRange = 6000.0f;
	constexpr float ChaseMemory = 3.0f;
	constexpr float FireConeDeg = 8.0f;
}

AArenaBotController::AArenaBotController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bWantsPlayerState = true;
	PrimaryActorTick.bCanEverTick = true;
}

float AArenaBotController::ReactionTime() const { return ReactionByShill[FMath::Clamp(Skill, 1, 5) - 1]; }
float AArenaBotController::AimErrorDegrees() const { return AimErrorBySkill[FMath::Clamp(Skill, 1, 5) - 1]; }
float AArenaBotController::TurnSpeedDegPerSec() const { return TurnSpeedBySkill[FMath::Clamp(Skill, 1, 5) - 1]; }

void AArenaBotController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	State = EBotState::Collect;
	Enemy = nullptr;
	CurrentGoal = nullptr;
	GetWorldTimerManager().SetTimer(ThinkTimerHandle, this, &AArenaBotController::Think, 0.2f, true, 0.5f);
}

void AArenaBotController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(ThinkTimerHandle);
	Super::OnUnPossess();
}

AArenaCharacter* AArenaBotController::FindVisibleEnemy() const
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return nullptr;
	}

	AArenaCharacter* Best = nullptr;
	float BestDistSq = FMath::Square(SightRange);
	const FVector Eye = MyPawn->GetPawnViewLocation();
	const AArenaPlayerState* MyPS = GetPlayerState<AArenaPlayerState>();

	for (TActorIterator<AArenaCharacter> It(GetWorld()); It; ++It)
	{
		AArenaCharacter* Candidate = *It;
		if (Candidate == MyPawn || Candidate->IsDead())
		{
			continue;
		}
		if (MyPS && MyPS->IsSameTeam(Candidate->GetPlayerState<AArenaPlayerState>()))
		{
			continue; // never target teammates
		}
		const float DistSq = FVector::DistSquared(Eye, Candidate->GetActorLocation());
		if (DistSq >= BestDistSq)
		{
			continue;
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(BotSight), false, MyPawn);
		Params.AddIgnoredActor(Candidate);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Candidate->GetActorLocation(), ECC_Visibility, Params))
		{
			Best = Candidate;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

APawn* AArenaBotController::FindEscortTarget() const
{
	const AArenaPlayerState* MyPS = GetPlayerState<AArenaPlayerState>();
	if (!MyPS || MyPS->TeamId == AArenaPlayerState::NoTeam)
	{
		return nullptr;
	}

	APawn* FriendlyCarrier = nullptr;
	for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
	{
		if (It->TeamId == MyPS->TeamId && It->FlagState == EArenaFlagState::Dropped)
		{
			return nullptr; // returning our own flag outranks escorting
		}
		if (It->TeamId != MyPS->TeamId && It->FlagState == EArenaFlagState::Carried &&
			It->GetCarrier() != GetPawn())
		{
			FriendlyCarrier = It->GetCarrier(); // enemy flag in a teammate's hands
		}
	}
	return FriendlyCarrier;
}

AActor* AArenaBotController::PickGoal() const
{
	const APawn* MyPawn = GetPawn();
	const UAbilitySystemComponent* ASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetPawn());
	const AArenaCharacter* MyCharacter = Cast<AArenaCharacter>(GetPawn());
	if (!MyPawn || !ASC || !MyCharacter)
	{
		return nullptr;
	}

	const float Health = ASC->GetNumericAttribute(UArenaHealthSet::GetHealthAttribute());
	const float Armor = ASC->GetNumericAttribute(UArenaHealthSet::GetArmorAttribute());
	const float Now = GetWorld()->GetTimeSeconds();

	// CTF objectives dominate item collection (attacker-by-default role).
	if (const AArenaPlayerState* MyPS = GetPlayerState<AArenaPlayerState>();
		MyPS && MyPS->TeamId != AArenaPlayerState::NoTeam)
	{
		AArenaFlag* MyFlag = nullptr;
		AArenaFlag* EnemyFlag = nullptr;
		for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
		{
			(It->TeamId == MyPS->TeamId ? MyFlag : EnemyFlag) = *It;
		}
		if (EnemyFlag && EnemyFlag->GetCarrier() == GetPawn() && MyFlag)
		{
			return MyFlag; // carrying: beeline home to capture
		}
		if (MyFlag && MyFlag->FlagState == EArenaFlagState::Dropped)
		{
			return MyFlag; // return our dropped flag
		}
		if (EnemyFlag && EnemyFlag->FlagState != EArenaFlagState::Carried && Health > 40.0f)
		{
			return EnemyFlag; // go steal
		}
	}

	AActor* Best = nullptr;
	float BestScore = 0.0f;

	for (TActorIterator<AArenaPickupSpawner> It(GetWorld()); It; ++It)
	{
		AArenaPickupSpawner* Spawner = *It;
		const UArenaItemDefinition* Item = Spawner->GetItemDefinition();
		if (!Item || !Spawner->GetActorEnableCollision()) // inactive = taken
		{
			continue;
		}
		if (const float* Until = AvoidUntil.Find(Spawner); Until && Now < *Until)
		{
			continue;
		}

		// Q3 fuzzy weights, reduced: weight x need / distance (be_ai_goal.c:1284).
		float Need = 1.0f;
		if (Item->Stat == EArenaPickupStat::Health)
		{
			Need = 1.5f - Health / 200.0f;
		}
		else if (Item->Stat == EArenaPickupStat::Armor)
		{
			Need = 1.2f - Armor / 200.0f;
		}
		else if (Item->GrantWeapon)
		{
			Need = MyCharacter->GetWeaponComponent()->HasWeapon(Item->GrantWeapon) ? 0.15f : 1.5f;
		}
		else if (Item->AmmoAttribute.IsValid())
		{
			Need = ASC->GetNumericAttribute(Item->AmmoAttribute) < 20.0f ? 0.8f : 0.1f;
		}

		const float Dist = FMath::Max(FVector::Dist(MyPawn->GetActorLocation(), Spawner->GetActorLocation()), 200.0f);
		const float UtilityNoise = FMath::FRandRange(1.0f, 1.0f + (5 - Skill) * 0.15f); // low skill = bad choices
		const float Score = Item->BotBaseWeight * FMath::Max(Need, 0.0f) * UtilityNoise / Dist;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Spawner;
		}
	}
	return Best;
}

void AArenaBotController::MoveToGoal(AActor* Goal)
{
	if (!Goal)
	{
		return;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Projected;
	// Tight vertical projection FIRST so the move ends on the goal's own poly
	// (flag plinth tops). The wide search alone snaps to the nearest floor
	// BESIDE the plinth - the bot "arrives" outside the touch sphere and camps
	// there forever re-issuing the same move.
	if (NavSys && (NavSys->ProjectPointToNavigation(
			Goal->GetActorLocation(), Projected, FVector(50.0f, 50.0f, 600.0f)) ||
		NavSys->ProjectPointToNavigation(
			Goal->GetActorLocation(), Projected, FVector(400.0f, 400.0f, 600.0f))))
	{
		const EPathFollowingRequestResult::Type Result = MoveToLocation(Projected.Location, 30.0f);
		UE_LOG(LogTemp, Verbose, TEXT("[BotDiag] %s MoveToLocation(%s proj) -> %d"),
			*GetNameSafe(GetPlayerState<APlayerState>()), *GetNameSafe(Goal), (int32)Result);
	}
	else
	{
		const EPathFollowingRequestResult::Type Result = MoveToActor(Goal, 30.0f);
		UE_LOG(LogTemp, Verbose, TEXT("[BotDiag] %s MoveToActor(%s, NO PROJECTION) -> %d"),
			*GetNameSafe(GetPlayerState<APlayerState>()), *GetNameSafe(Goal), (int32)Result);
	}
}

void AArenaBotController::UpdateWeaponChoice(float EnemyDistance)
{
	const AArenaCharacter* MyCharacter = Cast<AArenaCharacter>(GetPawn());
	const UAbilitySystemComponent* ASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetPawn());
	if (!MyCharacter || !ASC)
	{
		return;
	}
	UArenaWeaponComponent* Weapons = MyCharacter->GetWeaponComponent();

	auto HasAmmoFor = [&](TSubclassOf<UArenaWeaponDefinition> Class) -> bool
	{
		if (!Weapons->HasWeapon(Class))
		{
			return false;
		}
		const UArenaWeaponDefinition* Def = Class->GetDefaultObject<UArenaWeaponDefinition>();
		return !Def->AmmoAttribute.IsValid() || ASC->GetNumericAttribute(Def->AmmoAttribute) >= Def->AmmoPerShot;
	};

	// Q3-ish preference: rail at range, rockets/lightning/grenade at mid (never
	// point-blank), shotgun/plasma close, MG fallback, gauntlet when even MG is dry.
	TSubclassOf<UArenaWeaponDefinition> Choice = UArenaWD_Machinegun::StaticClass();
	if (EnemyDistance > 2200.0f && HasAmmoFor(UArenaWD_Railgun::StaticClass()))
	{
		Choice = UArenaWD_Railgun::StaticClass();
	}
	else if (EnemyDistance > 500.0f && HasAmmoFor(UArenaWD_RocketLauncher::StaticClass()))
	{
		Choice = UArenaWD_RocketLauncher::StaticClass();
	}
	else if (EnemyDistance > 500.0f && HasAmmoFor(UArenaWD_LightningGun::StaticClass()))
	{
		// Sustained mid-range hitscan - no splash self-risk, preferred over
		// Machinegun whenever it's available at all.
		Choice = UArenaWD_LightningGun::StaticClass();
	}
	else if (EnemyDistance > 500.0f && HasAmmoFor(UArenaWD_GrenadeLauncher::StaticClass()))
	{
		Choice = UArenaWD_GrenadeLauncher::StaticClass(); // indirect-fire fallback
	}
	else if (EnemyDistance < 500.0f && HasAmmoFor(UArenaWD_Shotgun::StaticClass()))
	{
		Choice = UArenaWD_Shotgun::StaticClass();
	}
	else if (EnemyDistance < 500.0f && HasAmmoFor(UArenaWD_PlasmaGun::StaticClass()))
	{
		Choice = UArenaWD_PlasmaGun::StaticClass(); // close-mid spam alternative
	}
	else if (!HasAmmoFor(UArenaWD_Machinegun::StaticClass()))
	{
		Choice = UArenaWD_Gauntlet::StaticClass();
	}
	Weapons->EquipWeapon(Choice);
}

void AArenaBotController::Think()
{
	APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}
	if (bPassive)
	{
		StopMovement();
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();

	// CTF: flag carriers flee home and never stop to fight (Q3 carrier behavior).
	bool bCarryingFlag = false;
	bool bObjectiveExists = false;
	for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
	{
		bObjectiveExists = true;
		if (It->GetCarrier() == MyPawn)
		{
			bCarryingFlag = true;
		}
	}
	if (bCarryingFlag)
	{
		State = EBotState::Collect;
		Enemy = nullptr;
		AActor* Goal = PickGoal(); // returns own flag base while carrying
		// Re-issue the move only when it actually changed or finished - reissuing
		// every think tick stutters the carrier into an easy target.
		if (Goal && (Goal != CurrentGoal.Get() || GetMoveStatus() == EPathFollowingStatus::Idle))
		{
			CurrentGoal = Goal;
			MoveToGoal(Goal);
		}
		return;
	}

	AArenaCharacter* Visible = FindVisibleEnemy();

	// Objective focus: after disengaging for the flag, IGNORE enemies beyond
	// point-blank for a window - otherwise the 0.2s think loop re-engages
	// instantly on an open map and the bot never crosses the field.
	if (Visible && Now < ObjectiveFocusUntil &&
		FVector::Dist(MyPawn->GetActorLocation(), Visible->GetActorLocation()) > 800.0f)
	{
		Visible = nullptr;
	}

	if (Visible)
	{
		if (Enemy != Visible)
		{
			FirstSeenTime = Now; // reaction gate re-arms on new target (ai_dmq3 REACTIONTIME)
			Enemy = Visible;
		}
		if (State != EBotState::Engage)
		{
			EngageStartTime = Now;
		}
		LastSeenTime = Now;
		LastKnownEnemyPos = Visible->GetActorLocation();
		LastKnownEnemyVel = Visible->GetVelocity();
		State = EBotState::Engage;

		// Objective pull: after 6s of fighting, break off toward the flag.
		if (bObjectiveExists && Now - EngageStartTime > 6.0f)
		{
			State = EBotState::Collect;
			Enemy = nullptr;
			LastSeenTime = Now - ChaseMemory; // don't fall into Chase
			CurrentGoal = nullptr;            // re-pick (flag branch dominates)
			ObjectiveFocusUntil = Now + 10.0f;
		}
	}
	else if (State == EBotState::Engage && Now - LastSeenTime < ChaseMemory)
	{
		State = EBotState::Chase;
	}
	else if (State == EBotState::Chase && Now - LastSeenTime >= ChaseMemory)
	{
		State = EBotState::Collect;
		Enemy = nullptr;
	}

	// TEMP diagnostics: state dump every ~5s per bot.
	if (FMath::Fmod(Now, 5.0f) < 0.21f)
	{
		const FVector P = MyPawn->GetActorLocation();
		UE_LOG(LogTemp, Verbose, TEXT("[BotDiag] %s state=%d pos=(%.0f,%.0f) goal=%s move=%d"),
			*GetNameSafe(GetPlayerState<APlayerState>()), (int32)State, P.X, P.Y,
			*GetNameSafe(CurrentGoal.Get()), (int32)GetMoveStatus());
	}

	switch (State)
	{
	case EBotState::Engage:
		UpdateEngage(Enemy.Get(), Now);
		break;

	case EBotState::Chase:
		MoveToLocation(LastKnownEnemyPos + LastKnownEnemyVel * 0.5f, 100.0f);
		break;

	case EBotState::Collect:
	default:
		// CTF escort: a teammate runs the flag - shadow them between fights
		// (Engage still preempts, so escorts do the fighting).
		if (APawn* Escort = FindEscortTarget())
		{
			CurrentGoal = nullptr;
			if (Now >= NextEscortRepathTime)
			{
				NextEscortRepathTime = Now + 1.0f;
				MoveToLocation(Escort->GetActorLocation(), 250.0f);
			}
			break;
		}
		if (!CurrentGoal.IsValid() || !CurrentGoal->GetActorEnableCollision() ||
			GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			if (CurrentGoal.IsValid() && GetMoveStatus() == EPathFollowingStatus::Idle)
			{
				// Arrived or failed: either way, look elsewhere for a while.
				AvoidUntil.Add(CurrentGoal, Now + 8.0f);
			}
			CurrentGoal = PickGoal();
			if (CurrentGoal.IsValid())
			{
				MoveToGoal(CurrentGoal.Get());
			}
			else if (Now >= NextWanderRepathTime)
			{
				// Nothing collectible reachable right now (everything taken/on
				// AvoidUntil cooldown, no CTF objective) - wander instead of
				// standing still forever (PLAN_OA_INTEGRATION.md's original spec
				// for this branch, never actually implemented).
				NextWanderRepathTime = Now + FMath::FRandRange(3.0f, 6.0f);
				if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
				{
					FNavLocation WanderPoint;
					if (NavSys->GetRandomReachablePointInRadius(MyPawn->GetActorLocation(), 3000.0f, WanderPoint))
					{
						MoveToLocation(WanderPoint.Location, 80.0f);
					}
				}
			}
		}
		break;
	}
}

void AArenaBotController::UpdateEngage(AArenaCharacter* TargetEnemy, float Now)
{
	APawn* MyPawn = GetPawn();
	if (!TargetEnemy || !MyPawn)
	{
		return;
	}

	const float Dist = FVector::Dist(MyPawn->GetActorLocation(), TargetEnemy->GetActorLocation());
	UpdateWeaponChoice(Dist);

	// Strafe-fight: hold a range band, dodge laterally (ATTACK_SKILL analog).
	if (Now >= NextStrafeTime)
	{
		NextStrafeTime = Now + FMath::FRandRange(1.0f, 2.0f);
		const FVector ToEnemy = (TargetEnemy->GetActorLocation() - MyPawn->GetActorLocation()).GetSafeNormal2D();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, ToEnemy);
		const float Side = FMath::RandBool() ? 1.0f : -1.0f;
		const float Approach = Dist > 1600.0f ? 500.0f : (Dist < 700.0f ? -500.0f : 0.0f);
		MoveToLocation(MyPawn->GetActorLocation() + Right * Side * 600.0f + ToEnemy * Approach, 80.0f);
	}

	// Re-roll the aim error occasionally; error shrinks the longer the target is tracked.
	if (Now >= NextAimErrorTime)
	{
		NextAimErrorTime = Now + 0.5f;
		const float Tracked = FMath::Clamp(Now - FirstSeenTime, 0.0f, 2.0f);
		const float ErrorDeg = AimErrorDegrees() * (1.0f - 0.35f * Tracked * 0.5f);
		CurrentAimError = FVector(0.0f,
			FMath::FRandRange(-ErrorDeg, ErrorDeg),
			FMath::FRandRange(-ErrorDeg, ErrorDeg));
	}

	TryFire(TargetEnemy, Now);
}

void AArenaBotController::TryFire(const AArenaCharacter* TargetEnemy, float Now)
{
	APawn* MyPawn = GetPawn();
	if (!TargetEnemy || !MyPawn || Now - FirstSeenTime < ReactionTime())
	{
		return;
	}

	const FVector ToTarget = TargetEnemy->GetActorLocation() - MyPawn->GetPawnViewLocation();
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(
		GetControlRotation().Vector(), ToTarget.GetSafeNormal())));
	if (Angle > FireConeDeg)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MyPawn))
	{
		ASC->TryActivateAbilityByClass(UArenaGA_Fire::StaticClass());
	}
}

void AArenaBotController::UpdateControlRotation(float DeltaTime, bool bUpdatePawn)
{
	// Aim smoothing while engaging: turn toward the (error-offset, optionally
	// lead) target at the skill-capped turn rate. Otherwise default behavior
	// (face the path direction).
	if (State != EBotState::Engage || !Enemy.IsValid() || !GetPawn())
	{
		Super::UpdateControlRotation(DeltaTime, bUpdatePawn);
		return;
	}
	const float DeltaSeconds = DeltaTime;

	FVector AimPoint = Enemy->GetActorLocation();

	// Projectile lead at skill >= 3 (ai_dmq3 aim_skill gate).
	if (Skill >= 3)
	{
		if (const AArenaCharacter* MyCharacter = Cast<AArenaCharacter>(GetPawn()))
		{
			if (const UArenaWeaponDefinition* Weapon = MyCharacter->GetWeaponComponent()->GetCurrentWeapon())
			{
				if (!Weapon->bHitscan && Weapon->ProjectileSpeed > 0.0f)
				{
					const float TravelTime =
						FVector::Dist(GetPawn()->GetActorLocation(), AimPoint) / Weapon->ProjectileSpeed;
					AimPoint += Enemy->GetVelocity() * TravelTime;
				}
			}
		}
	}

	FRotator Desired = (AimPoint - GetPawn()->GetPawnViewLocation()).Rotation();
	Desired.Pitch += CurrentAimError.Z;
	Desired.Yaw += CurrentAimError.Y;

	const FRotator NewRotation = FMath::RInterpConstantTo(
		GetControlRotation(), Desired, DeltaSeconds, TurnSpeedDegPerSec());
	SetControlRotation(NewRotation);

	if (bUpdatePawn)
	{
		GetPawn()->FaceRotation(NewRotation, DeltaSeconds);
	}
}
