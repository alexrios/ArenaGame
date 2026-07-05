// ArenaFramework

#pragma once

#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "ArenaCharacter.generated.h"

class UArenaAbilitySystemComponent;
class UArenaCharacterMovementComponent;
class UArenaWeaponComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
struct FOnAttributeChangeData;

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
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Arena|Character")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Arena|Character")
	UArenaWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }

	// Re-reads UArenaGameUserSettings (FOV) - called on spawn and live by the
	// settings screen.
	void ApplyUserSettings();

	// Fire feedback: owner plays immediately (predicted); server multicasts to remotes.
	void PlayFireEffects();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireFX();

protected:
	// Binds the PlayerState-owned ASC to this avatar.
	void InitAbilityActorInfo();

	// Haste: mirror the SpeedMultiplier attribute into the movement component
	// on server AND owning client so prediction stays consistent.
	void OnSpeedMultiplierChanged(const FOnAttributeChangeData& Data);
	FDelegateHandle SpeedMultiplierHandle;

	// Server: HealthSet ran out of health while this pawn was the avatar.
	void HandleOutOfHealth(AActor* EffectInstigator, AActor* EffectCauser, const struct FGameplayEffectSpec& Spec);

	// Server: damage landed on this pawn - hit-confirm the attacker.
	void HandleDamageTaken(AActor* EffectInstigator, float Damage);

	UFUNCTION()
	void OnRep_Dead();

	// Cosmetic death (runs on every machine): ragdoll, show own corpse.
	void PlayDeathEffects();

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	// Overkill death (health <= -40): the ragdoll launches instead of crumpling.
	UPROPERTY(Replicated)
	bool bGibbed = false;

	// Builds the transient default input actions + mapping context (no assets needed).
	void BuildDefaultInput();

	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	void Input_CrouchStart(const FInputActionValue& Value);
	void Input_CrouchStop(const FInputActionValue& Value);
	void Input_Fire(const FInputActionValue& Value);
	void Input_NextWeapon(const FInputActionValue& Value);
	void Input_PrevWeapon(const FInputActionValue& Value);
	void Input_ScoreboardShow(const FInputActionValue& Value);
	void Input_ScoreboardHide(const FInputActionValue& Value);

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UArenaWeaponComponent> WeaponComponent;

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

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextWeaponAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PrevWeaponAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ScoreboardAction;
};
