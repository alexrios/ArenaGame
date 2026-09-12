// ArenaFramework

#include "Weapons/ArenaGA_Fire.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Abilities/ArenaDamageEffects.h"
#include "ArenaGameplayTags.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaRewindComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Weapons/ArenaProjectile.h"
#include "Weapons/ArenaWeaponComponent.h"

UArenaGA_Fire::UArenaGA_Fire(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = ArenaGameplayTags::Ability_Weapon_Fire;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

bool UArenaGA_Fire::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AArenaCharacter* Character = Cast<AArenaCharacter>(ActorInfo->AvatarActor.Get());
	if (!Character || Character->IsDead())
	{
		return false;
	}

	const UArenaWeaponComponent* Weapons = Character->GetWeaponComponent();
	const UArenaWeaponDefinition* Weapon = Weapons ? Weapons->GetCurrentWeapon() : nullptr;
	if (!Weapon || !Weapons->CanFire())
	{
		return false;
	}

	// Ammo gate (unset attribute = infinite, gauntlet-style). A dry trigger pull
	// locks firing 0.5s and switches away - a deliberate side effect here, same
	// as Q3's PM_Weapon doing it inside the fire gate.
	if (Weapon->AmmoAttribute.IsValid())
	{
		const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC && ASC->GetNumericAttribute(Weapon->AmmoAttribute) < Weapon->AmmoPerShot)
		{
			Character->GetWeaponComponent()->NotifyDryFire();
			return false;
		}
	}

	return true;
}

void UArenaGA_Fire::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AArenaCharacter* Character = CastChecked<AArenaCharacter>(ActorInfo->AvatarActor.Get());
	ActivationAim = Character->GetBaseAimRotation().Vector();
	if (TriggerEventData && TriggerEventData->TargetData.Num() == 1)
	{
		const FGameplayAbilityTargetData* Data = TriggerEventData->TargetData.Get(0);
		if (Data && Data->GetScriptStruct() == FGameplayAbilityTargetData_LocationInfo::StaticStruct())
		{
			const auto* Aim = static_cast<const FGameplayAbilityTargetData_LocationInfo*>(Data);
			if (Aim->SourceLocation.LocationType == EGameplayAbilityTargetingLocationType::LiteralTransform)
			{
				const FQuat Rotation = Aim->SourceLocation.LiteralTransform.GetRotation();
				if (!Rotation.ContainsNaN() && Rotation.IsNormalized()) ActivationAim=Rotation.GetForwardVector();
			}
		}
	}
	UArenaWeaponComponent* Weapons = Character->GetWeaponComponent();
	const UArenaWeaponDefinition* Weapon = Weapons->GetCurrentWeapon();

	Weapons->NotifyFired();
	Character->PlayFireEffects(); // predicted locally; server multicasts to remotes

	if (HasAuthority(&ActivationInfo))
	{
		if (Weapon->AmmoAttribute.IsValid())
		{
			UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
			ASC->ApplyModToAttribute(Weapon->AmmoAttribute, EGameplayModOp::Additive, -Weapon->AmmoPerShot);
		}

		if (Weapon->bHitscan)
		{
			FireHitscan(Character, Weapon);
		}
		else
		{
			FireProjectile(Character, Weapon);
		}
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, false, false);
}

void UArenaGA_Fire::GetAim(const AArenaCharacter* Character, FVector& OutStart, FVector& OutDir) const
{
	// Fire from the CAMERA, not the weapon mesh (CalcMuzzlePoint, g_weapon.c:782).
	OutDir = ActivationAim;
	OutStart = Character->GetPawnViewLocation() + OutDir * 44.0f;
}

namespace
{
    TAutoConsoleVariable<int32> CVarArenaRewind(TEXT("Arena.Net.Rewind"), 1,
        TEXT("Server-side hitscan capsule rewind (0 disables for latency comparisons)."));
}

void UArenaGA_Fire::FireHitscan(AArenaCharacter* Character, const UArenaWeaponDefinition* Weapon) const
{
    FVector Start, Dir;
    GetAim(Character, Start, Dir);
    UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
    TArray<FArenaShotVisual> ShotVisuals;
    const APlayerController* PC = Cast<APlayerController>(Character->GetController());
    const APlayerState* PS = Character->GetPlayerState();
    // Derive a bounded rewind from server-observed RTT. Clients cannot choose arbitrary history.
    // Account for snapshot delivery, input delivery and visual smoothing; bots/host use current poses.
    const bool bRewind = CVarArenaRewind.GetValueOnGameThread() != 0 && PC && !PC->IsLocalController() && PS;
    const double Age = bRewind ? FMath::Clamp(PS->GetPingInMilliseconds() * 0.001 + Character->GetArenaMovementComponent()->NetworkSimulatedSmoothLocationTime, 0.0, UArenaRewindComponent::MaxRewindSeconds) : 0.0;
    const double ShotTime = Character->GetWorld()->GetTimeSeconds() - Age;
    struct FTarget { AArenaCharacter* Character; FArenaRewindPose Pose; };
    TArray<FTarget> Targets;
    FCollisionQueryParams WorldQuery(SCENE_QUERY_STAT(ArenaRewindWorld), false, Character);
    for (TActorIterator<AArenaCharacter> It(Character->GetWorld()); It; ++It)
    {
        AArenaCharacter* Target = *It;
        WorldQuery.AddIgnoredActor(Target);
        if (Target == Character || Target->IsDead() || Target->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
        FArenaRewindPose Pose;
        if (Age > 0)
        {
            if (!Target->GetRewindComponent()->GetPose(ShotTime, Pose)) continue;
        }
        else
        {
            Pose.Center = Target->GetActorLocation();
            Pose.Radius = Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
            Pose.HalfHeight = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        }
        Targets.Add({Target, Pose});
    }
    for (int32 Pellet = 0; Pellet < FMath::Max(Weapon->Pellets, 1); ++Pellet)
    {
        FVector PelletDir = Weapon->SpreadHalfAngleDeg > 0 ? FMath::VRandCone(Dir, FMath::DegreesToRadians(Weapon->SpreadHalfAngleDeg)) : Dir;
        FHitResult WorldHit;
        const FVector End = Start + PelletDir * Weapon->HitscanRange;
        const bool bWorldHit = Character->GetWorld()->LineTraceSingleByChannel(WorldHit, Start, End, ECC_Pawn, WorldQuery);
        const float WorldDistance = bWorldHit ? WorldHit.Distance : Weapon->HitscanRange;
        struct FBodyHit { AArenaCharacter* Character; float Distance; FVector Normal; };
        TArray<FBodyHit> Bodies;
        for (const FTarget& Target : Targets)
        {
            float Distance; FVector Normal;
            if (!Target.Character->IsDead() && UArenaRewindComponent::IntersectCapsule(Start, PelletDir, WorldDistance, Target.Pose, Distance, Normal))
                Bodies.Add({Target.Character, Distance, Normal});
        }
        Bodies.Sort([](const FBodyHit& A, const FBodyHit& B) { return A.Distance < B.Distance; });
        FArenaShotVisual Visual;
        Visual.End = bWorldHit ? WorldHit.ImpactPoint : End;
        Visual.Normal = WorldHit.ImpactNormal;
        Visual.bHit = bWorldHit;
        int32 BodiesLeft = FMath::Max(Weapon->MaxPenetrations, 0) + 1;
        for (const FBodyHit& Hit : Bodies)
        {
            UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Hit.Character);
            if (!TargetASC) continue;
            UArenaCombatStatics::ApplyArenaDamage(TargetASC, SourceASC, Weapon->Damage, Weapon->ModTag);
            UArenaCombatStatics::ApplyKnockback(Hit.Character, PelletDir, Weapon->Damage * UArenaCombatStatics::GetDamageOutputMultiplier(SourceASC));
            if (--BodiesLeft <= 0)
            {
                Visual.End = Start + PelletDir * Hit.Distance;
                Visual.Normal = Hit.Normal;
                Visual.bHit = true;
                break;
            }
        }
        if (BodiesLeft > 0 && bWorldHit)
        {
            if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(WorldHit.GetActor()))
                UArenaCombatStatics::ApplyArenaDamage(TargetASC, SourceASC, Weapon->Damage, Weapon->ModTag);
        }
        ShotVisuals.Add(Visual);
    }
    Character->MulticastHitscanFX(Weapon->WeaponSlot, ShotVisuals);
}

void UArenaGA_Fire::FireProjectile(AArenaCharacter* Character, const UArenaWeaponDefinition* Weapon) const
{
	FVector Start, Dir;
	GetAim(Character, Start, Dir);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Character;
	SpawnParams.Instigator = Character;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	UClass* ProjectileClass = Weapon->ProjectileClass ? Weapon->ProjectileClass.Get() : AArenaProjectile::StaticClass();
	AArenaProjectile* Projectile = GetWorld()->SpawnActor<AArenaProjectile>(
		ProjectileClass, Start, Dir.Rotation(), SpawnParams);
	if (Projectile)
	{
		Projectile->DirectDamage = Weapon->Damage;
		Projectile->SplashDamage = Weapon->SplashDamage;
		Projectile->SplashRadius = Weapon->SplashRadius;
		Projectile->DirectModTag = Weapon->ModTag;
		Projectile->SplashModTag = Weapon->ModTag;
		Projectile->SetLifeSpan(Weapon->ProjectileLifetime);
		Projectile->SetSpeed(Weapon->ProjectileSpeed);
		Projectile->ConfigureBallistics(Weapon->ProjectileGravityScale,
			Weapon->bProjectileBounce, Weapon->ProjectileFuseTime);
		Projectile->InitVisuals(Weapon->ProjectileMesh, Weapon->ExplosionSound, Weapon->WeaponSlot);
	}
}
