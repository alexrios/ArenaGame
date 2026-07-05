// ArenaFramework

#pragma once

#include "Engine/DeveloperSettings.h"
#include "ArenaDeveloperSettings.generated.h"

class AHUD;
class APawn;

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

	// Bots auto-added when a match starts (personal project: always someone to fight).
	UPROPERTY(Config, EditAnywhere, Category = "Bots", meta = (ClampMin = "0", ClampMax = "12"))
	int32 BotCount = 3;

	// Bot skill 1-5 (Q3: I Can Win .. Nightmare).
	UPROPERTY(Config, EditAnywhere, Category = "Bots", meta = (ClampMin = "1", ClampMax = "5"))
	int32 BotSkill = 3;

	// Pawn class for every Arena mode (project sets its dressed character here;
	// the framework never references game content directly).
	UPROPERTY(Config, EditAnywhere, Category = "Pawn")
	TSoftClassPtr<APawn> DefaultPawnClassOverride;

	// Match HUD class - lets ArenaUI (which depends on ArenaGameplay) supply the
	// widget-capable HUD without a circular module reference. Unset = debug HUD.
	UPROPERTY(Config, EditAnywhere, Category = "UI")
	TSoftClassPtr<AHUD> MatchHUDClassOverride;
};
