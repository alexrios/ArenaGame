// ArenaFramework

#pragma once

#include "GameFramework/GameState.h"
#include "ArenaGameState.generated.h"

/**
 * Replicated match state. M4 adds: match-end server timestamp (not a ticking
 * float), frag/time/capture limits, team scores, warmup sub-phase, duel queue.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaGameState : public AGameState
{
	GENERATED_BODY()

public:
	AArenaGameState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
