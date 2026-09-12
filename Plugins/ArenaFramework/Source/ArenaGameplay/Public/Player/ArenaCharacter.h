// ArenaFramework

#pragma once

#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "Weapons/ArenaCombatEffect.h"
#include "ArenaCharacter.generated.h"

class UArenaAbilitySystemComponent;
class UArenaCharacterMovementComponent;
class UArenaMD3BodyComponent;
class UArenaRewindComponent;
class UArenaPlayerModelData;
class UArenaViewModelComponent;
class UArenaWeaponComponent;
class UCameraComponent;
class UStaticMeshComponent;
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

	virtual void Jump() override;
	virtual void ClearJumpInput(float DeltaTime) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Fire feedback: owner plays immediately (predicted); server multicasts to remotes.
	void PlayFireEffects();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireFX();

	// Server-resolved endpoints keep tracers/impacts consistent with the actual hit.
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitscanFX(int32 WeaponSlot, const TArray<FArenaShotVisual>& Shots);

	FVector GetWeaponMuzzleLocation() const;
	UArenaRewindComponent* GetRewindComponent() const { return RewindComponent; }
	UPROPERTY(VisibleAnywhere) TObjectPtr<UArenaRewindComponent> RewindComponent;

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

	// Q3 EV_PAIN: pain vocal is audible to everyone nearby, not just the
	// victim, so it needs a real multicast (unlike hit-confirm, which is the
	// attacker's own client only).
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastNotifyPain(float HealthFraction);

	UFUNCTION()
	void OnRep_Dead();

	// Cosmetic death (runs on every machine): ragdoll, show own corpse.
	void PlayDeathEffects();

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	FVector CorpseVelocity = FVector::ZeroVector;

	// Overkill death (health <= -40): the ragdoll launches instead of crumpling.
	UPROPERTY(Replicated)
	bool bGibbed = false;

	// Which of the 3 BOTH_DEATH anims the MD3 body plays; rolled once per
	// death, before bDead is set, so it replicates alongside it.
	UPROPERTY(Replicated)
	uint8 DeathVariant = 0;

	// Loads PlayerState->CharacterModel's data asset into MD3BodyComponent,
	// applies TeamId's skin, and re-attaches ThirdPersonWeaponMesh to the
	// body's tag_weapon attach point. Bound to PlayerState's
	// OnCharacterInfoChanged (late join, mid-match team change); also called
	// directly once on possess.
	void RefreshCharacterModel();

	UPROPERTY(VisibleAnywhere, Category = "Arena|MD3")
	TObjectPtr<UArenaMD3BodyComponent> MD3BodyComponent;

	// Builds the transient default input actions + mapping context (no assets needed).
	void BuildDefaultInput();

	void Input_MoveForward(const FInputActionValue& Value);
	void Input_MoveBackward(const FInputActionValue& Value);
	void Input_MoveRight(const FInputActionValue& Value);
	void Input_MoveLeft(const FInputActionValue& Value);
	// Shared by the four handlers above: Axis.Y = forward(+)/back(-), Axis.X = right(+)/left(-).
	void ApplyMoveInput(const FVector2D& Axis);
	void Input_Look(const FInputActionValue& Value);
	void Input_CrouchStart(const FInputActionValue& Value);
	void Input_CrouchStop(const FInputActionValue& Value);
	void Input_Fire(const FInputActionValue& Value);
	void Input_NextWeapon(const FInputActionValue& Value);
	void Input_PrevWeapon(const FInputActionValue& Value);
	void Input_ScoreboardShow(const FInputActionValue& Value);
	void Input_ScoreboardHide(const FInputActionValue& Value);

	// Equipped-weapon visuals (UArenaWeaponDefinition::WorldMesh): a view model
	// only the owner sees, and a hand-attached model everyone else sees.
	void RefreshWeaponMeshes();

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UStaticMeshComponent> FirstPersonWeaponMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UStaticMeshComponent> ThirdPersonWeaponMesh;

	// Muzzle flash / spinning barrel, attached at the weapon mesh's own
	// tag_flash/tag_barrel sockets (Tools/stage_oa_assets.py). Hidden by
	// default; UArenaViewModelComponent drives visibility/spin.
	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UStaticMeshComponent> FirstPersonFlashMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UStaticMeshComponent> FirstPersonBarrelMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UStaticMeshComponent> ThirdPersonFlashMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UStaticMeshComponent> ThirdPersonBarrelMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UArenaViewModelComponent> ViewModelComponent;

	// Camera-relative view-model pose (Q3-style: right and below the eye).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Weapons")
	FVector FirstPersonWeaponOffset = FVector(30.0f, 14.0f, -16.0f);

	// Imported world-scale weapons need a smaller camera-space presentation.
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Weapons", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float FirstPersonWeaponScale = 0.55f;

	// hand_r-relative pose; MD3 weapons are X-forward, origin at the grip.
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Weapons")
	FVector ThirdPersonWeaponOffset = FVector(8.0f, 4.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Arena|Weapons")
	FRotator ThirdPersonWeaponRotation = FRotator(0.0f, 0.0f, 90.0f);

	// Suppresses the switch sound on the initial loadout refresh.
	bool bWeaponMeshInitialized = false;
	TWeakObjectPtr<AArenaCombatEffect> LightningBeam;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Weapons")
	TObjectPtr<UArenaWeaponComponent> WeaponComponent;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DefaultInputContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveForwardAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveBackwardAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveRightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveLeftAction;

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
