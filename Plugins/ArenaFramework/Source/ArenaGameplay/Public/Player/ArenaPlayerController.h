// ArenaFramework

#pragma once

#include "GameFramework/PlayerController.h"
#include "ArenaPlayerController.generated.h"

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

	//~APlayerController - client-side "I now own this pawn" hook; sends the
	// locally-configured character model to the server (bots skip this path,
	// ArenaBotSubsystem sets their PlayerState's CharacterModel directly).
	virtual void AcknowledgePossession(APawn* P) override;

	UFUNCTION(Server, Reliable)
	void ServerSetCharacterModel(FName ModelName);
};
