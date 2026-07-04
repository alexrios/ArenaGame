// ArenaGame

#pragma once

#include "Player/ArenaCharacter.h"
#include "ArenaGameCharacter.generated.h"

/**
 * Project character: AArenaCharacter dressed with the UE5 mannequin so players
 * and bots are visible/animated in multiplayer PIE. Content references live in
 * the project module by design - the ArenaFramework plugin stays asset-free.
 */
UCLASS()
class ARENAGAME_API AArenaGameCharacter : public AArenaCharacter
{
	GENERATED_BODY()

public:
	AArenaGameCharacter(const FObjectInitializer& ObjectInitializer);
};
