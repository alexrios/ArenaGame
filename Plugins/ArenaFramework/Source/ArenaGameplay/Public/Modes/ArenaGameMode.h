// ArenaFramework

#pragma once

#include "GameFramework/GameMode.h"
#include "ArenaGameMode.generated.h"

/**
 * Base arena game mode. Uses AGameMode's native MatchState for the
 * warmup -> live -> intermission flow (Q3 g_main.c CheckExitRules analog).
 * Mode subclasses (FFA/Duel/TDM/CTF) land in M4+; scoring is centralized in
 * ScoreKill (replacing Q3's scattered g_gametype branches).
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AArenaGameMode(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
