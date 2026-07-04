// ArenaFramework

#pragma once

#include "AIController.h"
#include "ArenaBotController.generated.h"

/**
 * Bot controller possessing the same AArenaCharacter as players.
 * bWantsPlayerState gives bots the same PlayerState + ability system path -
 * bots never call damage/spawn functions directly, only abilities (the modern
 * equivalent of Q3 bots synthesizing usercmd_t through the player path).
 * M5 adds: StateTree brain, goal scorer, perception, aim component.
 */
UCLASS()
class ARENAAI_API AArenaBotController : public AAIController
{
	GENERATED_BODY()

public:
	AArenaBotController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
