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

	/**
	 * Q3 knockback (g_combat.c:908-933): velocity += dir x 15.625 uu/s per point
	 * of damage (g_knockback 1000 / mass 200, scaled 3.125), capped at 200 points,
	 * with the friction-lockout window clamp(2xkb, 50, 200) ms. Applied even when
	 * damage is later zeroed by protections - momentum precedes protection.
	 * Note: base damage (pre-armor) - callers scale by GetDamageOutputMultiplier
	 * themselves so Quad's 3x lands on knockback the same way it does on health.
	 */
	static void ApplyKnockback(AActor* Victim, const FVector& Direction, float Damage);

	/**
	 * Pure math portion of ApplyKnockback. Factored out so the constants and clamp
	 * behavior can be unit-tested without spawning a character / movement component.
	 */
	static void ComputeKnockback(const FVector& Direction, float Damage, FVector& OutVelocity, float& OutLockoutSeconds);

	// The source's current damage-output multiplier (Quad = 3x, 1.0 base) -
	// combine with base damage before ApplyKnockback. Null SourceASC (world
	// damage) is always 1.0.
	static float GetDamageOutputMultiplier(const UAbilitySystemComponent* SourceASC);
};
