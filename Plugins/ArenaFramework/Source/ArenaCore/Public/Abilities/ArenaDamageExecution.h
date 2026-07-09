// ArenaFramework

#pragma once

#include "GameplayEffectExecutionCalculation.h"
#include "ArenaDamageExecution.generated.h"

/**
 * The Q3 damage pipeline (G_Damage, g_combat.c:821-1067), verified order:
 *   damage_in (x attacker's DamageOutputMultiplier - Quad, captured at spec
 *   creation = fire time) ->
 *   1. [knockback handled by the applier, not here - momentum precedes protection]
 *   2. team protection            (friendly-fire-off, gated by the Arena.FriendlyFire CVar)
 *   3. BattleSuit: radial -> 0, direct x0.5
 *   4. self-damage x0.5           (skipped for Environmental - Q3 attacker=world)
 *   5. floor at 1
 *   6. armor absorbs min(ceil(damage x 0.66), Armor)   (skipped for NoArmor)
 *   7. remainder -> IncomingDamage meta attribute (HealthSet converts to Health,
 *      gib at <= -40 handled there)
 * NoProtection bypasses steps 3-6 entirely (void kills, telefrag).
 */
UCLASS()
class ARENACORE_API UArenaDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UArenaDamageExecution();

	virtual void Execute_Implementation(
		const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
