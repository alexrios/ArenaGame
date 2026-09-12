// ArenaFramework

#include "Player/ArenaPlayerController.h"

#include "Components/AudioComponent.h"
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

void AArenaPlayerController::ClientPlayAnnouncer_Implementation(FName Cue)
{
	const FString CueStr = Cue.ToString();
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Sounds/Announcer/S_VO_%s.S_VO_%s"), *CueStr, *CueStr);
	if (USoundBase* Sound = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad()))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

void AArenaPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// Background match music, local-only ambiance - not gameplay, so no
	// server authority needed. Playlist loops via OnAudioFinished below;
	// naturally stops when the level travels to restart at match end.
	if (!IsLocalController())
	{
		return;
	}
	PlayRandomMusicTrack();
}

void AArenaPlayerController::PlayRandomMusicTrack()
{
	static const TCHAR* Tracks[] = { TEXT("M_OA01"), TEXT("M_OA02"), TEXT("M_OA06"),
		TEXT("M_OA07"), TEXT("M_OA08"), TEXT("M_OA13"), TEXT("M_OA14") };
	const TCHAR* Track = Tracks[FMath::RandRange(0, UE_ARRAY_COUNT(Tracks) - 1)];
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Music/%s.%s"), Track, Track);
	if (USoundBase* Music = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad()))
	{
		const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
		MusicComponent = UGameplayStatics::SpawnSound2D(this, Music, Settings ? Settings->MusicVolume : 0.25f);
		if (MusicComponent)
		{
			MusicComponent->OnAudioFinished.AddDynamic(this, &AArenaPlayerController::PlayRandomMusicTrack);
		}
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

void AArenaPlayerController::ApplyAudioSettings()
{
    if (MusicComponent)
        if (const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get()) MusicComponent->SetVolumeMultiplier(Settings->MusicVolume);
}
