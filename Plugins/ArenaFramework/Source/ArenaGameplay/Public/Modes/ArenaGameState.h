// ArenaFramework

#pragma once

#include "GameFramework/GameState.h"
#include "GameplayTagContainer.h"
#include "ArenaGameState.generated.h"

/** One kill-feed line, delivered via multicast; stored client-locally. */
USTRUCT()
struct FArenaKillFeedEntry
{
	GENERATED_BODY()

	FString KillerName;
	FString VictimName;
	FGameplayTag ModTag;
	float Time = 0.0f;
	bool bSuicide = false;
};

/**
 * Replicated match state: limits, match clock (server timestamps, never a
 * ticking float), winner, and the kill feed distribution point.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaGameState : public AGameState
{
	GENERATED_BODY()

public:
	AArenaGameState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Match")
	int32 FragLimit = 20;

	// 0 = no time limit (Q3 default).
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Match")
	int32 TimeLimitSeconds = 0;

	// Server world time when the match went live.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Match")
	float MatchStartServerTime = 0.0f;

	// Warmup: fighting allowed, scoring frozen (Q3 g_warmup). Everything resets
	// when the countdown at WarmupEndServerTime expires.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Match")
	bool bWarmup = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Match")
	float WarmupEndServerTime = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Match")
	FString WinnerName;

	// Team play (TDM/CTF). Index 0 = Red, 1 = Blue.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Team")
	bool bTeamGame = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Team")
	bool bFriendlyFire = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Team")
	TArray<int32> TeamScores;

	// Seconds remaining (negative during sudden death), or elapsed when no limit.
	UFUNCTION(BlueprintPure, Category = "Arena|Match")
	float GetMatchClockSeconds() const;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastKillFeed(const FString& KillerName, const FString& VictimName, FGameplayTag ModTag, bool bSuicide);

	// Client-local (fed by the multicast on every machine).
	TArray<FArenaKillFeedEntry> KillFeed;

	// Broadcast announcer VO to every client, e.g. Cue="Excellent" plays
	// /Game/Arena/OA/Sounds/Announcer/S_VO_Excellent. Reliable: unlike the
	// kill feed (which just adds a line to a log players can live without),
	// a dropped "FIGHT!" is a much more noticeable gap.
	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayAnnouncer(FName Cue);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
