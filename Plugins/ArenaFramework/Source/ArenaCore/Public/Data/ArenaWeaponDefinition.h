// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "ArenaWeaponDefinition.generated.h"

class AActor;
class UArenaGameplayAbility;
class USoundBase;
class UStaticMesh;
class UTexture2D;

/**
 * One row of Q3's per-weapon constants (extracted from g_weapon.c, g_missile.c,
 * bg_pmove.c weapon timing, bg_misc.c ammo). Distances/speeds pre-converted at
 * 1 qu = 3.125 uu. Drives the parameterized fire ability; nine assets cover the
 * base roster.
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaWeaponDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("ArenaWeapon"), GetFName());
	}

	// Identity ------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, Category = "Identity", meta = (Categories = "Arena.Weapon"))
	FGameplayTag WeaponTag;

	// HUD weapon-bar slot (Q3 weapon number: 1 gauntlet .. 9 BFG).
	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	int32 WeaponSlot = 1;

	// Firing --------------------------------------------------------------

	// Seconds between shots (Q3 addTime; Haste divides by 1.3).
	UPROPERTY(EditDefaultsOnly, Category = "Firing")
	float FireInterval = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Firing")
	float Damage = 100.0f;

	// Pellets per shot (shotgun 11, everything else 1).
	UPROPERTY(EditDefaultsOnly, Category = "Firing")
	int32 Pellets = 1;

	// Half-angle spread in degrees (MG 1.40, SG 4.89, 0 = exact).
	UPROPERTY(EditDefaultsOnly, Category = "Firing")
	float SpreadHalfAngleDeg = 0.0f;

	// Fire ability granted when this weapon is owned.
	UPROPERTY(EditDefaultsOnly, Category = "Firing")
	TSubclassOf<UArenaGameplayAbility> FireAbility = nullptr;

	// Hitscan ---------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, Category = "Hitscan")
	bool bHitscan = false;

	// Trace range (LG 2400; others effectively infinite -> large value).
	UPROPERTY(EditDefaultsOnly, Category = "Hitscan", meta = (EditCondition = "bHitscan"))
	float HitscanRange = 400000.0f;

	// Extra bodies the trace passes through (rail 4, g_weapon.c railgun loop).
	UPROPERTY(EditDefaultsOnly, Category = "Hitscan", meta = (EditCondition = "bHitscan"))
	int32 MaxPenetrations = 0;

	// Projectile ------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (EditCondition = "!bHitscan"))
	TSubclassOf<AActor> ProjectileClass = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (EditCondition = "!bHitscan"))
	float ProjectileSpeed = 2812.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (EditCondition = "!bHitscan"))
	float ProjectileLifetime = 15.0f;

	// Grenades: gravity (vs Q3's 800-equivalent world gravity), bounce, timed fuse.
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (EditCondition = "!bHitscan"))
	float ProjectileGravityScale = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (EditCondition = "!bHitscan"))
	bool bProjectileBounce = false;

	// Seconds until self-detonation; 0 = only on impact.
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (EditCondition = "!bHitscan"))
	float ProjectileFuseTime = 0.0f;

	// Splash ----------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, Category = "Splash")
	float SplashDamage = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Splash")
	float SplashRadius = 0.0f;

	// Ammo ------------------------------------------------------------------

	// Which UArenaAmmoSet attribute this weapon consumes (unset = infinite, gauntlet).
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FGameplayAttribute AmmoAttribute;

	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	float AmmoPerShot = 1.0f;

	// Ammo granted when picking up the weapon itself (map spawn tops up to this).
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	float WeaponPickupAmmo = 10.0f;

	// Ammo granted by this weapon's ammo box.
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	float AmmoBoxQuantity = 5.0f;

	// Switch timing ----------------------------------------------------------

	// Q3: 0.2s lower, 0.25s raise (bg_pmove.c:1484,1508).
	UPROPERTY(EditDefaultsOnly, Category = "Switching")
	float PutDownTime = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Switching")
	float RaiseTime = 0.25f;

	// Feedback / identity ------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, Category = "Feedback", meta = (Categories = "Arena.Damage.Mod"))
	FGameplayTag ModTag;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback", meta = (Categories = "GameplayCue"))
	FGameplayTag MuzzleCueTag;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCueTag;

	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> WorldMesh;

	// FP/TP hand mesh; null falls back to WorldMesh (most OA weapons only
	// have one model - the same one Q3 drops on death and holds in hand).
	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> ViewMesh;

	// Attached at the ViewMesh's "tag_flash" socket (Tools/stage_oa_assets.py
	// WEAPON_FLASH_BARREL); null = weapon has no muzzle flash geometry.
	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> MuzzleFlashMesh;

	// Attached at the ViewMesh's "tag_barrel" socket, spun by
	// UArenaViewModelComponent while firing (machinegun/gauntlet).
	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> BarrelMesh;

	// Per-weapon fine-tune added on top of ArenaCharacter's base FP offset
	// (some MD3 weapons sit slightly differently relative to their own origin).
	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	FVector ViewModelOffsetAdjust = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UTexture2D> Icon;

	// Visual mesh for spawned projectiles (rocket/grenade). X-forward, uu scale.
	UPROPERTY(EditDefaultsOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> ProjectileMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TSoftObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TSoftObjectPtr<USoundBase> ExplosionSound;
};
