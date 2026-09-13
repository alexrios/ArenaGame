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

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void HandleMatchHasStarted() override;

	/**
	 * Central kill funnel (replaces Q3's scattered g_gametype branches).
	 * ModTags carries the Arena.Damage.Mod.* means-of-death for the kill feed.
	 * Scoring lands in M4; for now: log + schedule respawn.
	 */
	virtual void PlayerKilled(AController* VictimController, AActor* Killer, const FGameplayTagContainer& ModTags);

	// End-game screen "Rematch": skip the rest of the intermission.
	void RequestImmediateRestart();

	// Pawn class comes from UArenaDeveloperSettings (project content override).
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	/**
	 * Q3 SelectRandomFurthestSpawnPoint (g_client.c): sort unoccupied starts by
	 * distance from the player's death spot, pick randomly among the farthest half.
	 * Initial spawns (no death location) pick randomly among unoccupied starts.
	 */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

protected:
	void RespawnPlayer(AController* Controller);

	/**
	 * Q3 CheckExitRules (g_main.c:1292): fraglimit reached by anyone ends the
	 * match; timelimit ends it unless the lead is tied (sudden death: play on
	 * until untied). Polled at 1 Hz and re-checked on every kill.
	 */
	virtual void CheckWinConditions();

	// Warmup countdown expired: wipe scores, respawn everyone, go live.
	virtual void EndWarmup();
	// The mode-specific scoring hook (replaces Q3's scattered g_gametype branches).
	virtual void ScoreKill(class AArenaPlayerState* KillerPS, class AArenaPlayerState* VictimPS, bool bSuicide);
	void EndArenaMatch(class AArenaPlayerState* Winner);
	void EndArenaMatchByName(const FString& WinnerName, int32 WinnerScore);
	// Post-intermission restart; Duel overrides with a soft restart (queue survives).
	virtual void TravelToRestart();

	// Simple auto-respawn until fire-to-respawn (Q3: min 1.7s, forced at g_forcerespawn).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Match")
	float RespawnDelay = 3.0f;

	// Intermission length before the map restarts.
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Match")
	float PostMatchRestartDelay = 8.0f;

	int32 FragLimit = 20;
	int32 TimeLimitSeconds = 0;
	float WarmupSeconds = 0.0f;
	FTimerHandle WinCheckTimerHandle;
	FTimerHandle RestartTimerHandle;
	FTimerHandle WarmupTimerHandle;
};
