// ArenaFramework

#pragma once

#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "ArenaCharacter.generated.h"

class UArenaAbilitySystemComponent;
class UArenaCharacterMovementComponent;

/**
 * The one character class for everyone - players and bots, all modes.
 * The ability system lives on AArenaPlayerState; this class initializes the
 * ASC's actor info on possession/respawn and forwards IAbilitySystemInterface.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AArenaCharacter(const FObjectInitializer& ObjectInitializer);

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UArenaCharacterMovementComponent* GetArenaMovementComponent() const;

	// Server: pawn possessed (players and bots).
	virtual void PossessedBy(AController* NewController) override;

	// Client: PlayerState replicated in.
	virtual void OnRep_PlayerState() override;

protected:
	// Binds the PlayerState-owned ASC to this avatar.
	void InitAbilityActorInfo();
};
