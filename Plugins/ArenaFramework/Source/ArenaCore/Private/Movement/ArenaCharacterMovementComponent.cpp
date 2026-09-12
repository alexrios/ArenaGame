// ArenaFramework

#include "Movement/ArenaCharacterMovementComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"

UArenaCharacterMovementComponent::UArenaCharacterMovementComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsReplicatedByDefault(true);
	SetMoveResponseDataContainer(ArenaMoveResponse);
	NetworkSimulatedSmoothLocationTime = 0.05f;
	NetworkSimulatedSmoothRotationTime = 0.033f;
	// Q3-derived baseline (1 qu = 3.125 uu). Feel-tuned in M1; record changes in TUNING.md.
	MaxWalkSpeed = 1000.0f;
	MaxWalkSpeedCrouched = 250.0f;			// pm_duckScale 0.25
	JumpZVelocity = 845.0f;					// 270 ups; apex ~143 uu
	GravityScale = 2.55f;					// 2500 uu/s^2 vs default 980
	MaxStepHeight = 56.0f;					// STEPSIZE 18 qu
	SetWalkableFloorZ(0.7f);				// MIN_WALK_NORMAL
	GroundFriction = 6.0f;					// pm_friction
	BrakingFriction = 6.0f;
	BrakingDecelerationWalking = 950.0f;	// pm_stopspeed constant-decel region approximation
	MaxAcceleration = 7000.0f;				// pm_accelerate 10 x wishspeed (tune M1)
	BrakingDecelerationFalling = 0.0f;		// no air braking in Q3
	AirControl = 0.0f;						// replaced by the Q3 PM_Accelerate rule below
	FallingLateralFriction = 0.0f;
	bCanWalkOffLedges = true;
	bCanWalkOffLedgesWhenCrouching = true;
	PerchRadiusThreshold = 0.0f;			// no ledge stickiness

	NavAgentProps.bCanCrouch = true;
	SetCrouchedHalfHeight(62.5f);			// Q3 crouch box 40 qu tall
}

float UArenaCharacterMovementComponent::GetMaxSpeed() const
{
	return Super::GetMaxSpeed() * FMath::Max(ArenaSpeedMultiplier, 0.0f);
}

void UArenaCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (IsFalling())
	{
		// PhysFalling calls CalcVelocity with Z zeroed and reapplies gravity itself,
		// so this operates purely on the lateral plane - same shape as PM_AirMove.
		ApplyQuakeAirAcceleration(DeltaTime);
		return;
	}

	if (IsMovingOnGround() && IsInFrictionLockout())
	{
		// Q3: during the knockback window the ground behaves like air
		// (bg_pmove.c:772-776) - no friction, air accelerate only.
		ApplyQuakeAirAcceleration(DeltaTime);
		return;
	}

	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

void UArenaCharacterMovementComponent::ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration)
{
	if (IsInFrictionLockout())
	{
		return;
	}
	Super::ApplyVelocityBraking(DeltaTime, Friction, BrakingDeceleration);
}

void UArenaCharacterMovementComponent::ApplyQuakeAirAcceleration(float DeltaTime)
{
	const FVector Accel = GetCurrentAcceleration();
	FVector WishDir = FVector(Accel.X, Accel.Y, 0.0f).GetSafeNormal();
	if (WishDir.IsNearlyZero())
	{
		return;
	}

	const float WishSpeed = GetMaxSpeed();

	// CPM flavor: stronger accelerate when input is (nearly) pure strafe.
	const ACharacter* Owner = GetCharacterOwner();
	float Accelerate = AirAccelerate;
	if (Owner && StrafeAccelerate != AirAccelerate)
	{
		const FVector Forward2D = Owner->GetActorForwardVector().GetSafeNormal2D();
		const float ForwardDot = FMath::Abs(FVector::DotProduct(WishDir, Forward2D));
		if (ForwardDot < 0.1f)
		{
			Accelerate = StrafeAccelerate;
		}
	}

	// PM_Accelerate (bg_pmove.c:240-257): the dot-product form. Do NOT "fix" this
	// to clamp total speed - the anisotropy IS the strafe-jump mechanic.
	const float CurrentSpeed = FVector::DotProduct(Velocity, WishDir);
	const float AddSpeed = WishSpeed - CurrentSpeed;
	if (AddSpeed > 0.0f)
	{
		const float AccelSpeed = FMath::Min(Accelerate * WishSpeed * DeltaTime, AddSpeed);
		Velocity += AccelSpeed * WishDir;
	}

	if (AirControlPower > 0.0f)
	{
		ApplyCpmAirControl(DeltaTime, WishDir);
	}
}

void UArenaCharacterMovementComponent::ApplyCpmAirControl(float DeltaTime, const FVector& WishDir)
{
	// CPM air control: on forward-only input, rotate lateral velocity toward
	// wishdir without changing speed. Redirects momentum; adds none.
	const ACharacter* Owner = GetCharacterOwner();
	if (!Owner)
	{
		return;
	}

	const FVector Forward2D = Owner->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right2D = FVector::CrossProduct(FVector::UpVector, Forward2D);
	const float SideInput = FVector::DotProduct(WishDir, Right2D);
	if (FMath::Abs(SideInput) > 0.1f)
	{
		return; // strafe input present: PM_Accelerate handles it
	}

	FVector Lateral(Velocity.X, Velocity.Y, 0.0f);
	const float Speed = Lateral.Size();
	if (Speed < KINDA_SMALL_NUMBER)
	{
		return;
	}

	Lateral /= Speed;
	const float Dot = FVector::DotProduct(Lateral, WishDir);
	if (Dot > 0.0f)
	{
		const float K = 32.0f * AirControlPower * Dot * Dot * DeltaTime;
		Lateral = (Lateral * Speed + WishDir * K).GetSafeNormal();
		Velocity.X = Lateral.X * Speed;
		Velocity.Y = Lateral.Y * Speed;
	}
}

void UArenaCharacterMovementComponent::AddArenaImpulse(const FVector& NewVelocity, bool bReplaceVelocity, float FrictionLockoutSeconds)
{
	if (bReplaceVelocity)
	{
		Launch(NewVelocity);
	}
	else
	{
		Velocity += NewVelocity;
		if (IsMovingOnGround() && NewVelocity.Z > 0.0f)
		{
			SetMovementMode(MOVE_Falling);
		}
	}

	if (FrictionLockoutSeconds > 0.0f)
	{
		StartFrictionLockout(FrictionLockoutSeconds);
	}
}

void UArenaCharacterMovementComponent::StartFrictionLockout(float Seconds)
{
    FrictionLockoutRemaining = FMath::Max(FrictionLockoutRemaining, Seconds);
    if (GetOwner()->HasAuthority() && CharacterOwner && !CharacterOwner->IsLocallyControlled())
        ForceClientAdjustment();
}
bool UArenaCharacterMovementComponent::IsInFrictionLockout() const { return FrictionLockoutRemaining > 0; }
bool UArenaCharacterMovementComponent::CanAttemptJump() const
{
    return JumpLockoutRemaining <= 0 && Super::CanAttemptJump();
}
void UArenaCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float Dt)
{
    FrictionLockoutRemaining = FMath::Max(0.0f, FrictionLockoutRemaining - Dt);
    JumpLockoutRemaining = FMath::Max(0.0f, JumpLockoutRemaining - Dt);
    Super::UpdateCharacterStateBeforeMovement(Dt);
}

void UArenaCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	// Q3: landing harder than 200 qu/s locks jumping for 250ms (bg_pmove.c:1184-1188).
	if (PreviousMovementMode == MOVE_Falling && IsMovingOnGround())
	{
		const float FallSpeed = -Velocity.Z;
		if (FallSpeed > HardLandingSpeed)
		{
			if (const UWorld* World = GetWorld())
			{
				JumpLockoutRemaining = JumpLockoutDuration;
			}
		}
	}

	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
}

namespace
{
    class FPredictionData_Arena : public FNetworkPredictionData_Client_Character
    {
    public:
        explicit FPredictionData_Arena(const UCharacterMovementComponent& C) : FNetworkPredictionData_Client_Character(C) {}
        virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FSavedMove_Arena()); }
    };
}
FNetworkPredictionData_Client* UArenaCharacterMovementComponent::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
        const_cast<UArenaCharacterMovementComponent*>(this)->ClientPredictionData = new FPredictionData_Arena(*this);
    return ClientPredictionData;
}
void FSavedMove_Arena::Clear()
{
    FSavedMove_Character::Clear(); FrictionRemaining = LandingRemaining = BufferRemaining = 0; SpeedMultiplier = 1;
}
void FSavedMove_Arena::SetMoveFor(ACharacter* Character, float Dt, FVector const& Accel, FNetworkPredictionData_Client_Character& Data)
{
    FSavedMove_Character::SetMoveFor(Character, Dt, Accel, Data);
    const auto* C = CastChecked<UArenaCharacterMovementComponent>(Character->GetCharacterMovement());
    FrictionRemaining = C->FrictionLockoutRemaining; LandingRemaining = C->JumpLockoutRemaining;
    BufferRemaining = C->JumpInputBufferRemaining; SpeedMultiplier = C->ArenaSpeedMultiplier;
}
void FSavedMove_Arena::PrepMoveFor(ACharacter* Character)
{
    FSavedMove_Character::PrepMoveFor(Character);
    auto* C = CastChecked<UArenaCharacterMovementComponent>(Character->GetCharacterMovement());
    if (C->bAuthoritativeReplay)
    {
        // Carry the corrected state through the replay and rewrite the saved history.
        FrictionRemaining=C->FrictionLockoutRemaining; LandingRemaining=C->JumpLockoutRemaining;
        SpeedMultiplier=C->ArenaSpeedMultiplier;
    }
    else
    {
        C->FrictionLockoutRemaining=FrictionRemaining; C->JumpLockoutRemaining=LandingRemaining;
        C->ArenaSpeedMultiplier=SpeedMultiplier;
    }
    C->JumpInputBufferRemaining=BufferRemaining;
}
bool FSavedMove_Arena::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const
{
    const auto* Other = static_cast<const FSavedMove_Arena*>(NewMove.Get());
    // Timer transitions / external impulses must not disappear into a combined move.
    return FrictionRemaining == 0 && Other->FrictionRemaining == 0 && LandingRemaining == 0 && Other->LandingRemaining == 0
        && BufferRemaining == 0 && Other->BufferRemaining == 0 && FMath::IsNearlyEqual(SpeedMultiplier, Other->SpeedMultiplier)
        && FSavedMove_Character::CanCombineWith(NewMove, Character, MaxDelta);
}

void FArenaMoveResponse::ServerFillResponseData(const UCharacterMovementComponent& Movement, const FClientAdjustment& Adjustment)
{
 FCharacterMoveResponseDataContainer::ServerFillResponseData(Movement,Adjustment);
 const auto& C=static_cast<const UArenaCharacterMovementComponent&>(Movement);
 FrictionRemaining=C.FrictionLockoutRemaining; LandingRemaining=C.JumpLockoutRemaining; SpeedMultiplier=C.ArenaSpeedMultiplier;
}
bool FArenaMoveResponse::Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* Map)
{
 const bool Good=FCharacterMoveResponseDataContainer::Serialize(Movement,Ar,Map);
 if (IsCorrection()) Ar << FrictionRemaining << LandingRemaining << SpeedMultiplier;
 return Good && !Ar.IsError();
}
void UArenaCharacterMovementComponent::ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& Response)
{
 Super::ClientHandleMoveResponse(Response);
 const auto* Data=GetPredictionData_Client_Character();
 // An old/expired response rejected by native CMC must not modify current state.
 if (Response.IsCorrection() && Data->bUpdatePosition && Data->LastAckedMove.IsValid()
     && Data->LastAckedMove->TimeStamp==Response.ClientAdjustment.TimeStamp)
 {
  const auto& ArenaResponse=static_cast<const FArenaMoveResponse&>(Response);
  FrictionLockoutRemaining=FMath::Max(0.f,ArenaResponse.FrictionRemaining);
  JumpLockoutRemaining=FMath::Max(0.f,ArenaResponse.LandingRemaining);
  ArenaSpeedMultiplier=FMath::Max(0.f,ArenaResponse.SpeedMultiplier);
  bAuthoritativeReplay=true;
 }
}
bool UArenaCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
 const bool Replayed=Super::ClientUpdatePositionAfterServerUpdate();
 bAuthoritativeReplay=false;
 return Replayed;
}
