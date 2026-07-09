// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "ArenaTeleporter.generated.h"

class ACharacter;
class UArrowComponent;
class UBoxComponent;
class UNavLinkComponent;

/** Where a teleporter exits. Face the arrow the way players should be spat out. */
UCLASS()
class ARENAGAMEPLAY_API AArenaTeleportDestination : public AActor
{
	GENERATED_BODY()

public:
	AArenaTeleportDestination();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Arena|Teleporter")
	TObjectPtr<UArrowComponent> DirectionArrow;
};

/**
 * Q3 trigger_teleport (TeleportPlayer, g_misc.c:79-124): velocity is NOT
 * preserved - the character exits at ExitSpeed along the destination's facing,
 * view snapped to the destination angles, with a 160ms friction lockout.
 * Server-authoritative; clients accept the single correction snap.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaTeleporter : public AActor
{
	GENERATED_BODY()

public:
	AArenaTeleporter();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

	UPROPERTY(EditInstanceOnly, Category = "Arena|Teleporter")
	TObjectPtr<AArenaTeleportDestination> Destination;

	// Q3: 400 qu/s -> 1250 uu/s out the back of the destination.
	UPROPERTY(EditAnywhere, Category = "Arena|Teleporter")
	float ExitSpeed = 1250.0f;

	// Q3: 160ms PMF_TIME_KNOCKBACK hold on exit (g_misc.c:101).
	UPROPERTY(EditAnywhere, Category = "Arena|Teleporter")
	float ExitFrictionLockout = 0.16f;

protected:
	// Q3 G_KillBox/MOD_TELEFRAG (g_misc.c): instantly kills anything already
	// occupying the exit point instead of letting two characters overlap.
	void Telefrag(const ACharacter* Teleporting, const FVector& ExitLocation) const;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Teleporter")
	TObjectPtr<UBoxComponent> TriggerVolume;

	// Pathfinding bridge across the (typically physically disconnected) gap a
	// teleporter spans - without this Recast has no way to route through it,
	// so any bot goal only reachable via a teleporter is unpathable.
	UPROPERTY(VisibleAnywhere, Category = "Arena|Teleporter")
	TObjectPtr<UNavLinkComponent> NavLink;
};
