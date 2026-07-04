// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ArenaItemDefinition.generated.h"

class UGameplayEffect;
class UStaticMesh;
class UTexture2D;

/**
 * Reconstruction of one bg_itemlist[] row (bg_misc.c): what a pickup grants and
 * how it respawns. Consumed by AArenaPickupSpawner and the bot goal scorer.
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("ArenaItem"), GetFName());
	}

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, Category = "Identity", meta = (Categories = "Arena.Item"))
	FGameplayTag ItemTag;

	// Seconds until this spawner refills (Q3: armor 25, health 35, ammo 40, powerup 120).
	UPROPERTY(EditDefaultsOnly, Category = "Respawn")
	float RespawnSeconds = 35.0f;

	// Powerups spawn 45 +/- 15s after match start (g_items.c:693-702).
	UPROPERTY(EditDefaultsOnly, Category = "Respawn")
	bool bDelayedInitialSpawn = false;

	// Effects applied to the collector (health/armor/ammo instant GEs, powerup duration GEs).
	UPROPERTY(EditDefaultsOnly, Category = "Grant")
	TArray<TSubclassOf<UGameplayEffect>> GrantedEffects;

	// SetByCaller Arena.Data.* magnitude fed to the granted effects (pickup amount).
	UPROPERTY(EditDefaultsOnly, Category = "Grant")
	float Quantity = 0.0f;

	// Respawn/pickup announced map-wide (powerups; players time off the sound).
	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	bool bGlobalAnnounce = false;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback", meta = (Categories = "GameplayCue"))
	FGameplayTag PickupCueTag;

	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> PickupMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UTexture2D> Icon;

	// Bot goal-scoring base weight (be_ai_goal.c fuzzy weights, simplified).
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	float BotBaseWeight = 1.0f;
};
