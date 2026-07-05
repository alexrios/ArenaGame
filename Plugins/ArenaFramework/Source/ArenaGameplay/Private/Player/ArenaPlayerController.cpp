// ArenaFramework

#include "Player/ArenaPlayerController.h"

#include "Kismet/GameplayStatics.h"
#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaPlayerState.h"
#include "Settings/ArenaGameUserSettings.h"
#include "Sound/SoundBase.h"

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

	// Q3 EV_HIT: the classic single "hit.wav" blip, local/UI - not spatialized.
	static const FSoftObjectPath HitSoundPath(TEXT("/Game/Arena/OA/Sounds/Announcer/S_HitConfirm.S_HitConfirm"));
	if (USoundBase* HitSound = Cast<USoundBase>(HitSoundPath.TryLoad()))
	{
		UGameplayStatics::PlaySound2D(this, HitSound);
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
