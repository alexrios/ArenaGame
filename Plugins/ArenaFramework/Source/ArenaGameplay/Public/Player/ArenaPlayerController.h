// ArenaFramework

#pragma once

#include "GameFramework/PlayerController.h"
#include "ArenaPlayerController.generated.h"

class UAudioComponent;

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

	// Q3 EV_HIT: your shot landed - flash the hitmarker on this client.
	UFUNCTION(Client, Unreliable)
	void ClientHitConfirm();

	// Per-client announcer VO (YouWin/YouLose - different per player, unlike
	// the broadcast cues on AArenaGameState).
	UFUNCTION(Client, Reliable)
	void ClientPlayAnnouncer(FName Cue);

	//~APlayerController - client-side "I now own this pawn" hook; sends the
	// locally-configured character model to the server (bots skip this path,
	// ArenaBotSubsystem sets their PlayerState's CharacterModel directly).
	virtual void AcknowledgePossession(APawn* P) override;

	void ApplyAudioSettings();

	UFUNCTION(Server, Reliable)
	void ServerSetCharacterModel(FName ModelName);

protected:
	//~AActor - starts looping background music locally (once per session,
	// not per-pawn-possession/respawn like AcknowledgePossession would be).
	virtual void BeginPlay() override;

	// Picks and plays one random OA track; rebinds itself to play the next
	// one when it finishes, so the playlist loops for the whole session
	// rather than going silent once the first track ends.
	UFUNCTION()
	void PlayRandomMusicTrack();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;
};
