// ArenaFramework

#include "Weapons/ArenaViewModelComponent.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "Settings/ArenaGameUserSettings.h"
#include "GameFramework/Controller.h"
#include "Movement/ArenaCharacterMovementComponent.h"

UArenaViewModelComponent::UArenaViewModelComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(false); // purely cosmetic, local prediction only
}

void UArenaViewModelComponent::SetTargets(USceneComponent* InViewMesh, const FVector& InBaseLocation, const FRotator& InBaseRotation,
	USceneComponent* InFirstPersonFlash, USceneComponent* InFirstPersonBarrel,
	USceneComponent* InThirdPersonFlash, USceneComponent* InThirdPersonBarrel)
{
	ViewMeshComp = InViewMesh;
	BaseLocation = InBaseLocation;
	BaseRotation = InBaseRotation;
	FirstPersonFlashComp = InFirstPersonFlash;
	FirstPersonBarrelComp = InFirstPersonBarrel;
	ThirdPersonFlashComp = InThirdPersonFlash;
	ThirdPersonBarrelComp = InThirdPersonBarrel;

	if (const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner()))
	{
		if (const AController* Controller = OwnerCharacter->GetController())
		{
			LastControlRotation = Controller->GetControlRotation();
		}
	}
}

void UArenaViewModelComponent::NotifyFire()
{
	KickAmount = 1.0f;
	LastFireTime = GetWorld()->GetTimeSeconds();
	FlashHideTime = LastFireTime + FlashVisibleDuration;
	BarrelRollDegrees = FMath::FRand() * 360.0f;
	if (FirstPersonFlashComp)
	{
		FirstPersonFlashComp->SetVisibility(true, true);
		FirstPersonFlashComp->SetRelativeRotation(FRotator(0.0f, 0.0f, BarrelRollDegrees));
	}
	if (ThirdPersonFlashComp)
	{
		ThirdPersonFlashComp->SetVisibility(true, true);
		ThirdPersonFlashComp->SetRelativeRotation(FRotator(0.0f, 0.0f, BarrelRollDegrees));
	}
}

void UArenaViewModelComponent::NotifyWeaponSwitch(float PutDownTime, float RaiseTime)
{
	SwitchStartTime = GetWorld()->GetTimeSeconds();
	SwitchPutDownTime = FMath::Max(PutDownTime, 0.0f);
	SwitchRaiseTime = FMath::Max(RaiseTime, 0.0f);
}

void UArenaViewModelComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	const float Now = GetWorld()->GetTimeSeconds();

	// --- flash unhide window ---
	if (FlashHideTime >= 0.0f && Now >= FlashHideTime)
	{
		FlashHideTime = -1.0f;
		if (FirstPersonFlashComp)
		{
			FirstPersonFlashComp->SetVisibility(false, true);
		}
		if (ThirdPersonFlashComp)
		{
			ThirdPersonFlashComp->SetVisibility(false, true);
		}
	}

	// --- barrel spin (machinegun/gauntlet) ---
	const bool bBarrelSpinning = (Now - LastFireTime) < BarrelSpinGraceWindow;
	const float BarrelAccel = bBarrelSpinning ? BarrelSpinUpSpeed : -BarrelCoastDownSpeed;
	BarrelSpinSpeed = FMath::Clamp(BarrelSpinSpeed + BarrelAccel * DeltaTime, 0.0f, BarrelMaxSpinSpeed);
	if (BarrelSpinSpeed > 0.0f)
	{
		BarrelRollDegrees = FMath::Fmod(BarrelRollDegrees + BarrelSpinSpeed * DeltaTime, 360.0f);
		if (FirstPersonBarrelComp)
		{
			FirstPersonBarrelComp->SetRelativeRotation(FRotator(0.0f, 0.0f, BarrelRollDegrees));
		}
		if (ThirdPersonBarrelComp)
		{
			ThirdPersonBarrelComp->SetRelativeRotation(FRotator(0.0f, 0.0f, BarrelRollDegrees));
		}
	}

	if (!ViewMeshComp || !OwnerCharacter || !OwnerCharacter->IsLocallyControlled())
	{
		return;
	}

	// --- bob (speed-driven sine cycle) ---
	float Speed = 0.0f;
	if (const UArenaCharacterMovementComponent* Movement =
		Cast<UArenaCharacterMovementComponent>(OwnerCharacter->GetCharacterMovement()))
	{
		Speed = (Movement->Velocity * FVector(1.0f, 1.0f, 0.0f)).Size();
		if (Movement->IsFalling())
		{
			Speed = 0.0f; // Q3 doesn't bob the view in the air
		}
	}
	const float SpeedFrac = FMath::Clamp(Speed / FMath::Max(BobSpeedForFullBob, 1.0f), 0.0f, 1.0f);
	BobPhase += DeltaTime * BobCyclesPerSecondAtFullSpeed * 2.0f * PI * FMath::Max(SpeedFrac, 0.0f);
	BobPhase = FMath::Fmod(BobPhase, 2.0f * PI);
	const float BobZ = FMath::Sin(BobPhase) * BobAmplitude * SpeedFrac;
	const float BobY = FMath::Cos(BobPhase * 0.5f) * BobAmplitude * 0.5f * SpeedFrac;

	// --- sway (view lags behind mouse turn) ---
	FRotator SwayTarget = FRotator::ZeroRotator;
	if (const AController* Controller = OwnerCharacter->GetController())
	{
		const FRotator ControlRotation = Controller->GetControlRotation();
		const float YawDelta = FMath::FindDeltaAngleDegrees(LastControlRotation.Yaw, ControlRotation.Yaw);
		const float PitchDelta = FMath::FindDeltaAngleDegrees(LastControlRotation.Pitch, ControlRotation.Pitch);
		LastControlRotation = ControlRotation;
		const float RatePerSec = DeltaTime > KINDA_SMALL_NUMBER ? 1.0f / DeltaTime : 0.0f;
		SwayTarget.Yaw = FMath::Clamp(-YawDelta * RatePerSec * SwayDegreesPerDegreePerSec * DeltaTime, -SwayMaxDegrees, SwayMaxDegrees);
		SwayTarget.Pitch = FMath::Clamp(-PitchDelta * RatePerSec * SwayDegreesPerDegreePerSec * DeltaTime, -SwayMaxDegrees, SwayMaxDegrees);
	}
	SwayOffset = FMath::RInterpTo(SwayOffset, SwayTarget, DeltaTime, SwayRecoverySpeed);

	// --- fire kick (exponential decay) ---
	KickAmount = FMath::FInterpTo(KickAmount, 0.0f, DeltaTime, KickDecaySpeed);

	// --- raise/drop over the weapon's own switch timing ---
	float DropZ = 0.0f;
	if (SwitchStartTime >= 0.0f)
	{
		const float Elapsed = Now - SwitchStartTime;
		const float TotalTime = SwitchPutDownTime + SwitchRaiseTime;
		if (Elapsed >= TotalTime || TotalTime <= 0.0f)
		{
			SwitchStartTime = -1.0f;
		}
		else if (Elapsed < SwitchPutDownTime)
		{
			// lowering the old weapon out of view
			const float Alpha = SwitchPutDownTime > 0.0f ? Elapsed / SwitchPutDownTime : 1.0f;
			DropZ = -FMath::InterpEaseIn(0.0f, 40.0f, Alpha, 2.0f);
		}
		else
		{
			// raising the new weapon into view
			const float Alpha = SwitchRaiseTime > 0.0f ? (Elapsed - SwitchPutDownTime) / SwitchRaiseTime : 1.0f;
			DropZ = -FMath::InterpEaseOut(40.0f, 0.0f, Alpha, 2.0f);
		}
	}

	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const float Motion = Settings ? Settings->WeaponMotionScale : 0.65f;
	const FVector Offset(0.0f, BobY * Motion, (BobZ - KickAmount * KickStrengthUU * 0.5f) * Motion + DropZ);
	ViewMeshComp->SetRelativeLocation(BaseLocation + Offset);
	ViewMeshComp->SetRelativeRotation(BaseRotation + SwayOffset * Motion + FRotator(-KickAmount * 4.0f * Motion, 0.0f, 0.0f));
}
