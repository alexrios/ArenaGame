// ArenaFramework

#pragma once

#include "Abilities/ArenaGameplayAbility.h"
#include "ArenaGA_Fire.generated.h"

class AArenaCharacter;
class UArenaWeaponDefinition;

/**
 * The one parameterized fire ability: reads the character's current weapon
 * definition and fires hitscan or projectile accordingly. LocalPredicted:
 * cosmetics run immediately on the owning client; damage and projectile
 * spawning are authority-only. Held fire re-activates via input Triggered
 * events, gated by the weapon component's refire timestamp (Q3 addTime).
 */
UCLASS()
class ARENAGAMEPLAY_API UArenaGA_Fire : public UArenaGameplayAbility
{
	GENERATED_BODY()

public:
	UArenaGA_Fire(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
		const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

protected:
	void FireHitscan(AArenaCharacter* Character, const UArenaWeaponDefinition* Weapon) const;
	void FireProjectile(AArenaCharacter* Character, const UArenaWeaponDefinition* Weapon) const;

	// Q3 CalcMuzzlePoint: eye position + 14 qu (44 uu) along aim.
	void GetAim(const AArenaCharacter* Character, FVector& OutStart, FVector& OutDir) const;
	FVector ActivationAim = FVector::ForwardVector;
};
