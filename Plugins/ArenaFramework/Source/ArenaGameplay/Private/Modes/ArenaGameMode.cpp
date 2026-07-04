// ArenaFramework

#include "Modes/ArenaGameMode.h"

#include "Modes/ArenaGameState.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaPlayerController.h"
#include "Player/ArenaPlayerState.h"

AArenaGameMode::AArenaGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	GameStateClass = AArenaGameState::StaticClass();
	PlayerControllerClass = AArenaPlayerController::StaticClass();
	PlayerStateClass = AArenaPlayerState::StaticClass();
	DefaultPawnClass = AArenaCharacter::StaticClass();
	HUDClass = AArenaDebugHUD::StaticClass();
}
