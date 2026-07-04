// ArenaFramework

#pragma once

#include "GameFramework/GameMode.h"
#include "GameplayTagContainer.h"
#include "ArenaGameMode.generated.h"

/**
 * Base arena game mode. Uses AGameMode's native MatchState for the
 * warmup -> live -> intermission flow (Q3 g_main.c CheckExitRules analog).
 * Mode subclasses (FFA/Duel/TDM/CTF) land in M4+; scoring is centralized in
 * ScoreKill (replacing Q3's scattered g_gametype branches).
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AArenaGameMode(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/**
	 * Central kill funnel (replaces Q3's scattered g_gametype branches).
	 * ModTags carries the Arena.Damage.Mod.* means-of-death for the kill feed.
	 * Scoring lands in M4; for now: log + schedule respawn.
	 */
	virtual void PlayerKilled(AController* VictimController, AActor* Killer, const FGameplayTagContainer& ModTags);

	/**
	 * Q3 SelectRandomFurthestSpawnPoint (g_client.c): sort unoccupied starts by
	 * distance from the player's death spot, pick randomly among the farthest half.
	 * Initial spawns (no death location) pick randomly among unoccupied starts.
	 */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

protected:
	void RespawnPlayer(AController* Controller);

	// Simple auto-respawn until fire-to-respawn (Q3: min 1.7s, forced at g_forcerespawn).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Match")
	float RespawnDelay = 3.0f;
};
