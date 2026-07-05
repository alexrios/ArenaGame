// ArenaFramework

#include "Player/ArenaPlayerController.h"

#include "Player/ArenaDebugHUD.h"

AArenaPlayerController::AArenaPlayerController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void AArenaPlayerController::ClientHitConfirm_Implementation()
{
	if (AArenaDebugHUD* ArenaHUD = GetHUD<AArenaDebugHUD>())
	{
		ArenaHUD->LastHitConfirmTime = GetWorld()->GetTimeSeconds();
	}
}
