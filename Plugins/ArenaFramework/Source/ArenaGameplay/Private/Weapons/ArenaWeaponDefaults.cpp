// ArenaFramework

#include "Weapons/ArenaWeaponDefaults.h"

#include "ArenaGameplayTags.h"
#include "Attributes/ArenaAmmoSet.h"
#include "Weapons/ArenaProjectile.h"

UArenaWD_Machinegun::UArenaWD_Machinegun()
{
	DisplayName = NSLOCTEXT("Arena", "Machinegun", "Machinegun");
	WeaponSlot = 2;
	FireInterval = 0.1f;			// bg_pmove.c:1658
	Damage = 7.0f;					// g_weapon.c:155 (5 in TDM - mode override later)
	bHitscan = true;
	SpreadHalfAngleDeg = 1.4f;		// spread 200 at 8192
	HitscanRange = 400000.0f;
	AmmoAttribute = UArenaAmmoSet::GetBulletsAttribute();
	ModTag = ArenaGameplayTags::Mod_Machinegun;
}

UArenaWD_RocketLauncher::UArenaWD_RocketLauncher()
{
	DisplayName = NSLOCTEXT("Arena", "RocketLauncher", "Rocket Launcher");
	WeaponSlot = 5;
	FireInterval = 0.8f;			// bg_pmove.c:1664
	Damage = 100.0f;				// g_missile.c:661
	bHitscan = false;
	ProjectileClass = AArenaProjectile::StaticClass();
	ProjectileSpeed = 2812.5f;		// 900 qu/s
	ProjectileLifetime = 15.0f;
	SplashDamage = 100.0f;
	SplashRadius = 375.0f;			// 120 qu
	AmmoAttribute = UArenaAmmoSet::GetRocketsAttribute();
	ModTag = ArenaGameplayTags::Mod_Rocket;
}

UArenaWD_Railgun::UArenaWD_Railgun()
{
	DisplayName = NSLOCTEXT("Arena", "Railgun", "Railgun");
	WeaponSlot = 7;
	FireInterval = 1.5f;			// bg_pmove.c:1669
	Damage = 100.0f;				// g_weapon.c:448
	bHitscan = true;
	SpreadHalfAngleDeg = 0.0f;
	HitscanRange = 400000.0f;		// TODO(M3): penetrate up to 4 bodies (MAX_RAIL_HITS)
	AmmoAttribute = UArenaAmmoSet::GetSlugsAttribute();
	ModTag = ArenaGameplayTags::Mod_Railgun;
}
