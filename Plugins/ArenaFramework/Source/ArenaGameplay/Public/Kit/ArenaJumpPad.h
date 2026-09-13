// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "ArenaJumpPad.generated.h"

class UBoxComponent;
class UNavLinkComponent;
class UStaticMeshComponent;

/**
 * Q3 trigger_push: launches characters on a ballistic arc whose APEX is the
 * target actor's location (AimAtTarget, g_trigger.c:160). Velocity is
 * REPLACED, not added (bg_misc.c:1447) - deterministic and client-predictable,
 * so the launch runs on both server and owning client (Q3's one predicted
 * trigger).
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaJumpPad : public AActor
{
	GENERATED_BODY()

public:
	AArenaJumpPad();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

	// The arc apex. Place a TargetPoint (or any actor) at the top of the flight.
	UPROPERTY(EditInstanceOnly, Category = "Arena|JumpPad")
	TObjectPtr<AActor> ApexTarget;

public:
	// Solves Q3's AimAtTarget for a launcher at StartLocation under Gravity (positive uu/s^2).
	static FVector SolveLaunchVelocity(const FVector& StartLocation, const FVector& Apex, float Gravity);

protected:

	UPROPERTY(VisibleAnywhere, Category = "Arena|JumpPad")
	TObjectPtr<UBoxComponent> TriggerVolume;

	UPROPERTY(VisibleAnywhere, Category = "Arena|JumpPad")
	TObjectPtr<UStaticMeshComponent> PadMesh;

	// Pathfinding shortcut pad -> apex so bots route through the pad.
	UPROPERTY(VisibleAnywhere, Category = "Arena|JumpPad")
	TObjectPtr<UNavLinkComponent> NavLink;
};
