// ArenaFramework

#pragma once

#include "AttributeSet.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ArenaItemDefinition.generated.h"

class UArenaWeaponDefinition;
class UGameplayEffect;
class USoundBase;
class UStaticMesh;
class UTexture2D;

/** What a stat pickup restores. Ammo/powerups use GrantedEffects instead. */
UENUM(BlueprintType)
enum class EArenaPickupStat : uint8
{
	None,
	Health,
	Armor
};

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

	// Stat pickups (health/armor): which attribute and its pickup cap.
	// Q3: health 25/50 cap at MaxHealth(100); health 5 / Mega / all armor cap at 200.
	// Can't grab at cap (BG_CanItemBeGrabbed) - the item stays.
	UPROPERTY(EditDefaultsOnly, Category = "Grant")
	EArenaPickupStat Stat = EArenaPickupStat::None;

	UPROPERTY(EditDefaultsOnly, Category = "Grant")
	float StatCap = 100.0f;

	// Ammo boxes: which UArenaAmmoSet attribute Quantity refills (cap 200).
	UPROPERTY(EditDefaultsOnly, Category = "Grant")
	FGameplayAttribute AmmoAttribute;

	// Weapon pickups: grants the weapon and tops ammo up to its WeaponPickupAmmo.
	UPROPERTY(EditDefaultsOnly, Category = "Grant")
	TSubclassOf<UArenaWeaponDefinition> GrantWeapon;

	// Respawn/pickup announced map-wide (powerups; players time off the sound).
	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	bool bGlobalAnnounce = false;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback", meta = (Categories = "GameplayCue"))
	FGameplayTag PickupCueTag;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TSoftObjectPtr<USoundBase> PickupSound;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TSoftObjectPtr<USoundBase> RespawnSound;

	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> PickupMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UTexture2D> Icon;

	// Bot goal-scoring base weight (be_ai_goal.c fuzzy weights, simplified).
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	float BotBaseWeight = 1.0f;
};
