// ArenaFramework

#pragma once

#include "Components/ActorComponent.h"
#include "ArenaViewModelComponent.generated.h"

class USceneComponent;

/**
 * Cosmetic Q3-style first-person weapon feel: speed-driven view bob, mouse-
 * turn sway lag, exponential fire kick, raise/drop over the weapon's own
 * switch timing, muzzle flash unhide with a random roll, and machinegun/
 * gauntlet barrel spin-up. Purely additive on top of whatever base pose the
 * owner (ArenaCharacter) sets - no gameplay effect, safe to strip entirely.
 */
UCLASS(ClassGroup = (Arena), meta = (BlueprintSpawnableComponent))
class ARENAGAMEPLAY_API UArenaViewModelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UArenaViewModelComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// FP view mesh gets bob/sway/kick/raise-drop; the four flash/barrel
	// components (any may be null) get flash-unhide + spin only (no bob/sway -
	// Q3 doesn't wobble the muzzle flash independently of the gun).
	void SetTargets(USceneComponent* InViewMesh, const FVector& InBaseLocation, const FRotator& InBaseRotation,
		USceneComponent* InFirstPersonFlash, USceneComponent* InFirstPersonBarrel,
		USceneComponent* InThirdPersonFlash, USceneComponent* InThirdPersonBarrel);

	// Q3 cgame: fire kick + muzzle flash unhide (~0.055s, random roll) + barrel spin-up tick.
	void NotifyFire();

	// Starts the raise/drop pose over the given durations (weapon switch).
	void NotifyWeaponSwitch(float PutDownTime, float RaiseTime);

protected:
	UPROPERTY()
	TObjectPtr<USceneComponent> ViewMeshComp;
	UPROPERTY()
	TObjectPtr<USceneComponent> FirstPersonFlashComp;
	UPROPERTY()
	TObjectPtr<USceneComponent> FirstPersonBarrelComp;
	UPROPERTY()
	TObjectPtr<USceneComponent> ThirdPersonFlashComp;
	UPROPERTY()
	TObjectPtr<USceneComponent> ThirdPersonBarrelComp;

	FVector BaseLocation = FVector::ZeroVector;
	FRotator BaseRotation = FRotator::ZeroRotator;

	float BobPhase = 0.0f;
	FRotator LastControlRotation = FRotator::ZeroRotator;
	FRotator SwayOffset = FRotator::ZeroRotator;
	float KickAmount = 0.0f;

	float SwitchStartTime = -1.0f;
	float SwitchPutDownTime = 0.0f;
	float SwitchRaiseTime = 0.0f;

	float FlashHideTime = -1.0f;
	float LastFireTime = -1000.0f;
	float BarrelSpinSpeed = 0.0f; // degrees/sec, current
	float BarrelRollDegrees = 0.0f;

	// --- tunables (record feel changes in TUNING.md) ---
	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BobAmplitude = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BobSpeedForFullBob = 1000.0f; // uu/s (Q3 run speed)

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BobCyclesPerSecondAtFullSpeed = 2.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float SwayDegreesPerDegreePerSec = 0.05f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float SwayMaxDegrees = 3.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float SwayRecoverySpeed = 8.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float KickStrengthUU = 6.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float KickDecaySpeed = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float FlashVisibleDuration = 0.055f;

	// A weapon still counts as "spinning" this long after its last shot
	// (machinegun refires every 0.1s, so sustained fire never gaps this).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BarrelSpinGraceWindow = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BarrelSpinUpSpeed = 900.0f; // degrees/sec^2 while spinning

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BarrelCoastDownSpeed = 300.0f; // degrees/sec^2 while coasting down

	UPROPERTY(EditDefaultsOnly, Category = "Arena|ViewModel")
	float BarrelMaxSpinSpeed = 1440.0f; // degrees/sec (4 rev/s)
};
