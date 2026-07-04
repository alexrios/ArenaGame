// ArenaFramework

#pragma once

#include "Engine/DeveloperSettings.h"
#include "ArenaDeveloperSettings.generated.h"

/**
 * Project-level framework defaults (the Q3 server-cvar replacement).
 * Shipped defaults live here; live-iteration knobs are Arena.* console variables;
 * per-content values are data assets.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Arena Framework"))
class ARENACORE_API UArenaDeveloperSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UArenaDeveloperSettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Project")); }

	// g_knockback: velocity added per point of damage = KnockbackScale * damage / KnockbackMass.
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	float KnockbackScale = 1000.0f;

	// Q3 player mass used by the knockback formula (g_combat.c:913).
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	float KnockbackMass = 200.0f;

	// g_warmup: warmup countdown seconds.
	UPROPERTY(Config, EditAnywhere, Category = "Match")
	float WarmupDuration = 20.0f;

	// Minimum seconds before a dead player may fire-to-respawn (g_combat.c:628).
	UPROPERTY(Config, EditAnywhere, Category = "Match")
	float RespawnDelay = 1.7f;

	// g_forcerespawn: seconds after which respawn is forced.
	UPROPERTY(Config, EditAnywhere, Category = "Match")
	float ForcedRespawnDelay = 20.0f;

	// Q3 fraglimit default 20; 0 disables. Travel URL ?fraglimit= overrides.
	UPROPERTY(Config, EditAnywhere, Category = "Match")
	int32 FragLimit = 20;

	// Q3 timelimit in minutes; 0 disables (default). ?timelimit= overrides.
	UPROPERTY(Config, EditAnywhere, Category = "Match")
	int32 TimeLimitMinutes = 0;
};
