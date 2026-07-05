// ArenaFramework

#pragma once

#include "Modes/ArenaGameMode.h"
#include "ArenaDuelGameMode.generated.h"

/**
 * Duel (GT_TOURNAMENT), v1: plain 1v1 FFA rules. The Q3 challenger queue
 * (spectators rotate in, loser to the back, winner stays) is deferred -
 * for a personal project, restart-with-one-bot covers the loop.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaDuelGameMode : public AArenaGameMode
{
	GENERATED_BODY()
};
