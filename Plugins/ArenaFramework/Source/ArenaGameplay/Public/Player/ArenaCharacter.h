// ArenaFramework

#pragma once

#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "ArenaCharacter.generated.h"

class UArenaAbilitySystemComponent;
class UArenaCharacterMovementComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * The one character class for everyone - players and bots, all modes.
 * The ability system lives on AArenaPlayerState; this class initializes the
 * ASC's actor info on possession/respawn and forwards IAbilitySystemInterface.
 *
 * Input: if no UArenaInputConfig asset is provided (M1), a transient default
 * WASD/mouse mapping is built in C++ so the framework works with zero assets.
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

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

protected:
	// Binds the PlayerState-owned ASC to this avatar.
	void InitAbilityActorInfo();

	// Builds the transient default input actions + mapping context (no assets needed).
	void BuildDefaultInput();

	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	void Input_CrouchStart(const FInputActionValue& Value);
	void Input_CrouchStop(const FInputActionValue& Value);

	UPROPERTY(VisibleAnywhere, Category = "Arena|Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DefaultInputContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;
};
