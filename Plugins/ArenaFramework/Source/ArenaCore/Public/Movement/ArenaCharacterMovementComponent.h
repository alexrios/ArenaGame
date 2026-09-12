// ArenaFramework

#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "ArenaCharacterMovementComponent.generated.h"

/** Extra authoritative state attached to CMC corrections (never supplied by the client). */
struct ARENACORE_API FArenaMoveResponse : FCharacterMoveResponseDataContainer
{
 float FrictionRemaining=0, LandingRemaining=0, SpeedMultiplier=1;
 virtual void ServerFillResponseData(const UCharacterMovementComponent& Movement, const FClientAdjustment& Adjustment) override;
 virtual bool Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* Map) override;
};

/**
 * Arena movement: CMC tuned toward Q3 conventions (1 qu = 3.125 uu).
 *
 * Reference targets (bg_pmove.c / bg_local.h, converted):
 *  - Run speed 320 ups -> 1000 uu/s          - Gravity 800 -> 2500 uu/s^2
 *  - Jump velocity 270 -> ~845 uu/s (Z SET)  - Step height 18 qu -> 56 uu
 *  - Ground accel 10, friction 6             - Air accelerate 1.0 (PM_Accelerate rule)
 *
 * Air movement replaces CMC's AirControl steering with Q3's PM_Accelerate
 * (bg_pmove.c:240): only the velocity component along wishdir below wishspeed
 * is accelerated, which allows air speed gain from near-perpendicular input
 * (the strafe-jump mechanic), plus an optional CPM-style air-control turn
 * ("CPMA-lite" — modern arena feel without frame-perfect technique).
 * Both rules are deterministic functions of (velocity, input, dt): safe for
 * CMC prediction with no extra saved-move data.
 */
UCLASS()
class ARENACORE_API UArenaCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UArenaCharacterMovementComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~UCharacterMovementComponent
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& Response) override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	friend struct FArenaMoveResponse;
	float JumpInputBufferRemaining = 0.0f;
	friend class FSavedMove_Arena;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration) override;
	virtual float GetMaxSpeed() const override;
	virtual bool CanAttemptJump() const override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	//~End UCharacterMovementComponent

	/**
	 * External velocity API (knockback, jump pads, teleporters).
	 * bReplaceVelocity: jump pads/teleporters REPLACE velocity (Q3 semantics);
	 * knockback ADDS. FrictionLockout > 0 suppresses ground friction and uses
	 * air acceleration on ground for that window (Q3 PMF_TIME_KNOCKBACK).
	 */
	UFUNCTION(BlueprintCallable, Category = "Arena|Movement")
	void AddArenaImpulse(const FVector& NewVelocity, bool bReplaceVelocity, float FrictionLockoutSeconds = 0.0f);

	/** Starts the friction-lockout window without touching velocity (teleporter exit). */
	UFUNCTION(BlueprintCallable, Category = "Arena|Movement")
	void StartFrictionLockout(float Seconds);

	/** True while the Q3-style knockback window suppresses ground friction. */
	UFUNCTION(BlueprintPure, Category = "Arena|Movement")
	bool IsInFrictionLockout() const;

	// --- Q3-style air movement tunables (record changes in TUNING.md) ---

	// pm_airaccelerate. 1.0 = Q3 baseline.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Arena|Air", meta = (ClampMin = "0"))
	float AirAccelerate = 1.0f;

	// CPM-style air-control turn strength applied on forward-only input. 0 = pure Q3.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Arena|Air", meta = (ClampMin = "0"))
	float AirControlPower = 0.3f;

	// Extra accelerate on pure-lateral (strafe key) input, CPM style. 1.0 = same as AirAccelerate.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Arena|Air", meta = (ClampMin = "0"))
	float StrafeAccelerate = 1.0f;

	// Landing with |fall speed| above this locks jumping for JumpLockoutDuration (Q3: 200 qu/s -> 625, 250ms).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Arena|Jump")
	float HardLandingSpeed = 625.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Arena|Jump")
	float JumpLockoutDuration = 0.25f;

	// Speed multiplier hook (Haste). M2 syncs this from the CombatSet attribute on
	// both server and owning client so prediction stays consistent.
	UPROPERTY(BlueprintReadWrite, Category = "Arena|Movement")
	float ArenaSpeedMultiplier = 1.0f;

protected:
	// Q3 PM_Accelerate (bg_pmove.c:240) on the 2D plane.
	void ApplyQuakeAirAcceleration(float DeltaTime);

	// CPM air-control: rotate velocity toward wishdir on forward-only input.
	void ApplyCpmAirControl(float DeltaTime, const FVector& WishDir);

	FArenaMoveResponse ArenaMoveResponse;
	bool bAuthoritativeReplay = false;
	// Remaining simulation time, advanced identically during prediction and replay.
	float FrictionLockoutRemaining = 0.0f;
	float JumpLockoutRemaining = 0.0f;
};

// Extra state must follow each saved move when CMC replays after a server correction.
class ARENACORE_API FSavedMove_Arena : public FSavedMove_Character
{
public:
    float FrictionRemaining = 0, LandingRemaining = 0, BufferRemaining = 0, SpeedMultiplier = 1;
    virtual void Clear() override;
    virtual void SetMoveFor(ACharacter* Character, float Dt, FVector const& Accel, FNetworkPredictionData_Client_Character& Data) override;
    virtual void PrepMoveFor(ACharacter* Character) override;
    virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override;
};
