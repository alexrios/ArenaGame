// ArenaGame

#pragma once

#include "Player/ArenaCharacter.h"
#include "ArenaGameCharacter.generated.h"

/**
 * Project character override target. The visible body comes entirely from
 * AArenaCharacter's OA MD3 pipeline now (see RefreshCharacterModel) - this
 * class exists only so the project can configure a pawn class without
 * touching the (asset-free by design) ArenaFramework plugin.
 */
UCLASS()
class ARENAGAME_API AArenaGameCharacter : public AArenaCharacter
{
	GENERATED_BODY()

public:
	AArenaGameCharacter(const FObjectInitializer& ObjectInitializer);
};
