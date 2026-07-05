// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "ArenaFlag.generated.h"

class USphereComponent;
class UStaticMeshComponent;

UENUM()
enum class EArenaFlagState : uint8 { Home, Carried, Dropped };

/**
 * CTF flag (g_team.c rules): enemies take it from home or the ground; its own
 * team touches a dropped flag to return it instantly (+1 return); capturing
 * requires touching your own HOME flag while carrying the enemy's. Dropped
 * flags auto-return after 30s (g_items.c:591). Carrier death drops it in place.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaFlag : public AActor
{
	GENERATED_BODY()

public:
	AArenaFlag();

	virtual void BeginPlay() override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Which team OWNS this flag (0 Red, 1 Blue).
	UPROPERTY(EditAnywhere, Category = "Arena|Flag")
	uint8 TeamId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_FlagState)
	EArenaFlagState FlagState = EArenaFlagState::Home;

	APawn* GetCarrier() const { return Carrier.Get(); }

	// Server: carrier died - leave the flag at the death spot.
	void Drop(const FVector& Location);

	// Server: send home (return touch, auto-return, or post-capture).
	void ReturnHome();

protected:
	void PickUp(APawn* NewCarrier);

	UFUNCTION()
	void OnRep_FlagState();

	UPROPERTY(VisibleAnywhere, Category = "Arena|Flag")
	TObjectPtr<USphereComponent> TouchVolume;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Flag")
	TObjectPtr<UStaticMeshComponent> FlagMesh;

	TWeakObjectPtr<APawn> Carrier;
	FVector HomeLocation = FVector::ZeroVector;
	FTimerHandle AutoReturnTimerHandle;
};
