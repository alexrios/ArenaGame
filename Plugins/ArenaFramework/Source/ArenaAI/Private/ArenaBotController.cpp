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
#include "Navigation/PathFollowingComponent.h"
#include "Player/ArenaCharacter.h"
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

	for (TActorIterator<AArenaCharacter> It(GetWorld()); It; ++It)
	{
		AArenaCharacter* Candidate = *It;
		if (Candidate == MyPawn || Candidate->IsDead())
		{
			continue;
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

	// Q3-ish preference: rail at range, rockets at mid (never point-blank), MG fallback.
	TSubclassOf<UArenaWeaponDefinition> Choice = UArenaWD_Machinegun::StaticClass();
	if (EnemyDistance > 2200.0f && HasAmmoFor(UArenaWD_Railgun::StaticClass()))
	{
		Choice = UArenaWD_Railgun::StaticClass();
	}
	else if (EnemyDistance > 500.0f && HasAmmoFor(UArenaWD_RocketLauncher::StaticClass()))
	{
		Choice = UArenaWD_RocketLauncher::StaticClass();
	}
	else if (EnemyDistance < 500.0f && HasAmmoFor(UArenaWD_Shotgun::StaticClass()))
	{
		Choice = UArenaWD_Shotgun::StaticClass();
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
	const float Now = GetWorld()->GetTimeSeconds();

	if (AArenaCharacter* Visible = FindVisibleEnemy())
	{
		if (Enemy != Visible)
		{
			FirstSeenTime = Now; // reaction gate re-arms on new target (ai_dmq3 REACTIONTIME)
			Enemy = Visible;
		}
		LastSeenTime = Now;
		LastKnownEnemyPos = Visible->GetActorLocation();
		LastKnownEnemyVel = Visible->GetVelocity();
		State = EBotState::Engage;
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
				MoveToActor(CurrentGoal.Get(), 30.0f);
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
