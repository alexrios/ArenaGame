// ArenaFramework

#pragma once

#include "GameFramework/PlayerController.h"
#include "ArenaPlayerController.generated.h"

/**
 * Player controller. M1 adds Enhanced Input -> input-tag routing into the
 * ability system (UArenaInputConfig).
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AArenaPlayerController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
