// ArenaFramework

#pragma once

#include "GameplayEffect.h"
#include "GameplayEffectExecutionCalculation.h"
#include "ArenaPeriodicEffects.generated.h"

/**
 * Q3 over-max decay (ClientTimerActions, g_active.c:456-466): health above
 * MaxHealth and armor above MaxHealth each tick down 1 per second. This is the
 * heartbeat of the item economy - spawn bonus (125) and MegaHealth drain back.
 */
UCLASS()
class ARENACORE_API UArenaDecayExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UArenaDecayExecution();

	virtual void Execute_Implementation(
		const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};

/** Infinite 1 Hz periodic effect running the decay execution. Applied at spawn. */
UCLASS()
class ARENACORE_API UArenaGE_OverMaxDecay : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UArenaGE_OverMaxDecay();
};

/** Quad Damage: DamageOutputMultiplier x3 for 30s (g_quadfactor). */
UCLASS()
class ARENACORE_API UArenaGE_Quad : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UArenaGE_Quad();
};

/** Haste: SpeedMultiplier x1.3 for 30s (movement + fire rate read it). */
UCLASS()
class ARENACORE_API UArenaGE_Haste : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UArenaGE_Haste();
};

/** Regen tick: +15/s below MaxHealth, +5/s below 2x (g_active.c:441-455). */
UCLASS()
class ARENACORE_API UArenaRegenExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UArenaRegenExecution();

	virtual void Execute_Implementation(
		const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};

/** Regeneration powerup: 30s of the regen tick. */
UCLASS()
class ARENACORE_API UArenaGE_Regen : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UArenaGE_Regen();
};
