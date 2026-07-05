// ArenaFramework

#include "Player/ArenaPlayerController.h"

#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaPlayerState.h"
#include "Settings/ArenaGameUserSettings.h"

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

void AArenaPlayerController::AcknowledgePossession(APawn* P)
{
	Super::AcknowledgePossession(P);
	if (const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		ServerSetCharacterModel(FName(*Settings->PlayerModel));
	}
}

void AArenaPlayerController::ServerSetCharacterModel_Implementation(FName ModelName)
{
	if (AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		ArenaPS->SetCharacterModel(ModelName);
	}
}
