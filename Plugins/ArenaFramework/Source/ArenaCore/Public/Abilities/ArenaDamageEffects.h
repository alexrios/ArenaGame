// ArenaFramework

#pragma once

#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "ArenaDamageEffects.generated.h"

class UAbilitySystemComponent;

/**
 * The one instant damage GameplayEffect: SetByCaller Arena.Data.Damage through
 * UArenaDamageExecution. Behavior variants (no-armor, radial, environmental,
 * MOD identity) travel as dynamic asset tags on the spec, so a single C++ class
 * covers every damage source.
 */
UCLASS()
class ARENACORE_API UArenaGE_Damage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UArenaGE_Damage();
};

/** Helpers for applying Arena damage without hand-rolling specs everywhere. */
UCLASS()
class ARENACORE_API UArenaCombatStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Applies pipeline damage to TargetASC. SourceASC may equal TargetASC
	 * (self-damage) or be null for world damage (pass Environmental in Tags).
	 * ModTag identifies the means of death for the kill feed.
	 */
	static void ApplyArenaDamage(
		UAbilitySystemComponent* TargetASC,
		UAbilitySystemComponent* SourceASC,
		float Damage,
		FGameplayTag ModTag,
		const FGameplayTagContainer& ExtraTags = FGameplayTagContainer());
};
