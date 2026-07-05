// ArenaFramework

#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ArenaMenuGameMode.generated.h"

/** Front-end HUD: creates the C++ main-menu widget and hands input to UI. */
UCLASS()
class ARENAUI_API AArenaMenuHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
};

/** Game mode for L_MainMenu: spectator pawn + the menu HUD, no match logic. */
UCLASS()
class ARENAUI_API AArenaMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AArenaMenuGameMode();
};
