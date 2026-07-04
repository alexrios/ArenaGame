// ArenaFramework

#pragma once

#include "GameFramework/HUD.h"
#include "ArenaDebugHUD.generated.h"

/**
 * Dev HUD: speed readout in uu/s and Q3 ups (uu / 3.125) - the essential
 * instrument for movement tuning (M1). Replaced by the real UMG HUD in M4;
 * this stays available behind a toggle for regression checks.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
