// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "ArenaPickupSpawner.generated.h"

class UArenaItemDefinition;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Q3 item spawner: idle (visible, bobbing/rotating, grabbable) <-> taken
 * (hidden, server respawn timer). Only bActive replicates; cosmetics run
 * locally. Q3 rules honored: can't grab at stat cap (item stays), per-item
 * respawn times (armor 25s, health 35s).
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaPickupSpawner : public AActor
{
	GENERATED_BODY()

public:
	AArenaPickupSpawner();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, Category = "Arena|Pickup")
	TSubclassOf<UArenaItemDefinition> ItemDefinition;

	const UArenaItemDefinition* GetItemDefinition() const;

protected:
	// Server: returns true if the item was actually granted (Q3 BG_CanItemBeGrabbed).
	bool TryGrant(AActor* Collector) const;

	void Respawn();

	UFUNCTION()
	void OnRep_Active();

	UPROPERTY(ReplicatedUsing = OnRep_Active)
	bool bActive = true;

	// Last state OnRep_Active saw; suppresses audio on the initial replication.
	bool bLastActiveState = true;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Pickup")
	TObjectPtr<USphereComponent> PickupVolume;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Pickup")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	FTimerHandle RespawnTimerHandle;
};
