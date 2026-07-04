// ArenaFramework

#include "Movement/ArenaCharacterMovementComponent.h"

UArenaCharacterMovementComponent::UArenaCharacterMovementComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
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
	AirControl = 0.30f;						// placeholder until Q3 PM_Accelerate air rule lands (M1)
	bCanWalkOffLedges = true;
	bCanWalkOffLedgesWhenCrouching = true;
	PerchRadiusThreshold = 0.0f;			// no ledge stickiness

	NavAgentProps.bCanCrouch = true;
	SetCrouchedHalfHeight(62.5f);			// Q3 crouch box 40 qu tall
}
