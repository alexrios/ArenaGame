// ArenaGame

#pragma once

#include "Modes/ArenaGameMode.h"
#include "ArenaGameGameMode.generated.h"

/** Project game mode: framework rules with the mannequin-dressed pawn. */
UCLASS()
class ARENAGAME_API AArenaGameGameMode : public AArenaGameMode
{
	GENERATED_BODY()

public:
	AArenaGameGameMode(const FObjectInitializer& ObjectInitializer);
};
