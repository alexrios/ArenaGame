// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "ArenaMoverPlatform.generated.h"

class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EArenaMoverMode : uint8
{
	// Smooth cosine loop along MoveOffset (func_bobbing / auto-looping func_plat).
	Loop,
	// Continuous rotation around the local Z axis (func_rotating).
	Rotate
};

/**
 * Q3 func_* movers, modernized: the pose is a deterministic function of the
 * replicated server world time (the modern equivalent of Q3's trType/trTime
 * trajectories) - no transform replication, no jitter, and CMC based-movement
 * carries riders natively. Triggered two-stop doors/plats come later; the
 * gym needs deterministic loops.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaMoverPlatform : public AActor
{
	GENERATED_BODY()

public:
	AArenaMoverPlatform();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Arena|Mover")
	EArenaMoverMode Mode = EArenaMoverMode::Loop;

	// Loop: world-space offset at the far end of the cycle.
	UPROPERTY(EditAnywhere, Category = "Arena|Mover", meta = (EditCondition = "Mode == EArenaMoverMode::Loop"))
	FVector MoveOffset = FVector(0.0f, 0.0f, 400.0f);

	// Seconds for one full cycle (out and back) or one revolution.
	UPROPERTY(EditAnywhere, Category = "Arena|Mover", meta = (ClampMin = "0.1"))
	float Period = 6.0f;

	// Cycle phase offset in seconds (stagger multiple movers).
	UPROPERTY(EditAnywhere, Category = "Arena|Mover")
	float PhaseOffset = 0.0f;

protected:
	double GetSynchronizedTime() const;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Mover")
	TObjectPtr<UStaticMeshComponent> PlatformMesh;

	FVector InitialLocation = FVector::ZeroVector;
	FRotator InitialRotation = FRotator::ZeroRotator;
};
