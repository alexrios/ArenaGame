// ArenaFramework

#include "Weapons/ArenaGA_Fire.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/ArenaDamageEffects.h"
#include "ArenaGameplayTags.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Player/ArenaCharacter.h"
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

	// Ammo gate (unset attribute = infinite, gauntlet-style).
	if (Weapon->AmmoAttribute.IsValid())
	{
		const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC && ASC->GetNumericAttribute(Weapon->AmmoAttribute) < Weapon->AmmoPerShot)
		{
			// TODO(M3): 0.5s dry-fire lockout + autoswitch away (bg_pmove.c:1634).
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

void UArenaGA_Fire::GetAim(const AArenaCharacter* Character, FVector& OutStart, FVector& OutDir)
{
	// Fire from the CAMERA, not the weapon mesh (CalcMuzzlePoint, g_weapon.c:782).
	OutDir = Character->GetBaseAimRotation().Vector();
	OutStart = Character->GetPawnViewLocation() + OutDir * 44.0f;
}

void UArenaGA_Fire::FireHitscan(AArenaCharacter* Character, const UArenaWeaponDefinition* Weapon) const
{
	FVector Start, Dir;
	GetAim(Character, Start, Dir);

	UAbilitySystemComponent* SourceASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);

	for (int32 Pellet = 0; Pellet < FMath::Max(Weapon->Pellets, 1); ++Pellet)
	{
		FVector PelletDir = Dir;
		if (Weapon->SpreadHalfAngleDeg > 0.0f)
		{
			PelletDir = FMath::VRandCone(Dir, FMath::DegreesToRadians(Weapon->SpreadHalfAngleDeg));
		}

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaHitscan), false, Character);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + PelletDir * Weapon->HitscanRange,
			ECC_Pawn, Params))
		{
			continue;
		}

		// TODO(M3): impact GameplayCue + lag-compensated rewind traces.
		if (AActor* HitActor = Hit.GetActor())
		{
			if (UAbilitySystemComponent* TargetASC =
				UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitActor))
			{
				UArenaCombatStatics::ApplyArenaDamage(TargetASC, SourceASC, Weapon->Damage, Weapon->ModTag);
				UArenaCombatStatics::ApplyKnockback(HitActor, PelletDir, Weapon->Damage);
			}
		}
	}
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
	}
}
