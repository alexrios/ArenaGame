// ArenaFramework

#pragma once

#include "Modes/ArenaGameMode.h"
#include "ArenaTeamGameMode.generated.h"

/**
 * Team Deathmatch (GT_TEAM): players auto-balanced onto Red/Blue, team scores
 * accumulate frags (teamkills and suicides subtract), first team to the frag
 * limit wins; sudden death on tie at the timelimit. Friendly fire is off by
 * default (Arena.FriendlyFire cvar; knockback always applies - Q3).
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaTeamGameMode : public AArenaGameMode
{
	GENERATED_BODY()

public:
	virtual void HandleMatchHasStarted() override;
	virtual void RestartPlayer(AController* NewPlayer) override;

protected:
	virtual void ScoreKill(AArenaPlayerState* KillerPS, AArenaPlayerState* VictimPS, bool bSuicide) override;
	virtual void CheckWinConditions() override;

	void AddTeamScore(uint8 TeamId, int32 Delta);
	int32 CountTeamMembers(uint8 TeamId) const;
};
