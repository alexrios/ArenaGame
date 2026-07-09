// ArenaFramework

#pragma once

#include "Modes/ArenaGameMode.h"
#include "ArenaDuelGameMode.generated.h"

class AArenaPlayerState;

/**
 * Duel (GT_TOURNAMENT, g_arenas.c): the two lowest queue indices play 1v1,
 * everyone else waits pawnless in FIFO order. The loser rotates to the back,
 * the winner stays, and the next bout is a SOFT restart (scores wiped in
 * place, no server travel) so the queue survives - RestartGame would recreate
 * every PlayerState and forget it.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaDuelGameMode : public AArenaGameMode
{
	GENERATED_BODY()

public:
	// Assigns queue slots on first spawn request; only active duelers get pawns.
	virtual void RestartPlayer(AController* NewPlayer) override;

	// A disconnecting active dueler otherwise leaves CheckWinConditions() stuck
	// forever at "nobody to lose to yet" (< 2 active duelers) - there is no
	// other event that ends a Duel bout, so the match (and the whole queue
	// behind it) never advances.
	virtual void Logout(AController* Exiting) override;

protected:
	// Base logic restricted to the two active duelers (a waiting spectator at
	// 0 points must never out-rank duelers driven negative by suicides).
	virtual void CheckWinConditions() override;

	// Soft restart: rotate the loser out, wipe scores, respawn the new pair.
	virtual void TravelToRestart() override;

	TArray<AArenaPlayerState*> GetActiveDuelers() const;
	bool IsActiveDueler(const AArenaPlayerState* PS) const;
	int32 MaxQueueIndex() const;
};
