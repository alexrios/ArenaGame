// ArenaFramework

#pragma once

#include "Modes/ArenaTeamGameMode.h"
#include "ArenaCTFGameMode.generated.h"

class AArenaFlag;
class AArenaCharacter;

/**
 * Capture the Flag (GT_CTF): team score = captures (+1 each, capturelimit 8
 * default via ?capturelimit=); frags score individually only. Capturing
 * requires your own flag home. Carrier death drops the flag in place.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaCTFGameMode : public AArenaTeamGameMode
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PlayerKilled(AController* VictimController, AActor* Killer, const FGameplayTagContainer& ModTags) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	// Called by the home flag when one of its team touches it.
	void TryCapture(AArenaCharacter* Toucher, class AArenaPlayerState* ToucherPS);

	void NotifyFlagEvent(const FString& Message);

	AArenaFlag* FindFlag(uint8 TeamId) const;
	AArenaFlag* FindFlagCarriedBy(const APawn* Pawn) const;

protected:
	// CTF: frags score individually (no team score from kills - captures only).
	virtual void ScoreKill(AArenaPlayerState* KillerPS, AArenaPlayerState* VictimPS, bool bSuicide) override;

	// Also sends both flags home when the match goes live.
	virtual void EndWarmup() override;

private:
	// Drops the flag carried by Pawn (if any) and posts the DROPPED feed message.
	// Shared by the death (PlayerKilled) and disconnect (Logout) paths - a carrier
	// who disconnects never dies, so without this the flag stays Carried forever.
	void DropFlagCarriedBy(const APawn* Pawn);
};
