// ArenaFramework

#pragma once

#include "GameFramework/Actor.h"
#include "ArenaHurtVolume.generated.h"

class UBoxComponent;

/**
 * Q3 trigger_hurt: periodic damage volume (default 5 dmg at 1 Hz, SLOW-flag
 * behavior) or instant-kill (void, dmg 9999 + NO_PROTECTION).
 * M1: server-side detection + logging; the actual GameplayEffect application
 * lands with the damage pipeline in M2 so armor/protection rules apply uniformly.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaHurtVolume : public AActor
{
	GENERATED_BODY()

public:
	AArenaHurtVolume();

	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

	UPROPERTY(EditAnywhere, Category = "Arena|Hurt")
	float DamagePerTick = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Arena|Hurt")
	float TickInterval = 1.0f;

	// Void volumes: kill outright, bypass armor and protection (MOD_TRIGGER_HURT).
	UPROPERTY(EditAnywhere, Category = "Arena|Hurt")
	bool bInstantKill = false;

protected:
	void HurtTick();

	UPROPERTY(VisibleAnywhere, Category = "Arena|Hurt")
	TObjectPtr<UBoxComponent> TriggerVolume;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Victims;

	FTimerHandle HurtTimerHandle;
};
