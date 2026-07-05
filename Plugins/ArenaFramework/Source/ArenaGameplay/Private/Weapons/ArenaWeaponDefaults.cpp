// ArenaFramework

#include "Weapons/ArenaWeaponDefaults.h"

#include "ArenaGameplayTags.h"
#include "Attributes/ArenaAmmoSet.h"
#include "Weapons/ArenaProjectile.h"

// OpenArena-derived assets, imported by Tools/ImportOAAssets.py (GPLv2 content,
// kept out of the plugin: content lives in the project's /Game/Arena/OA tree).
namespace
{
	FSoftObjectPath OAAsset(const TCHAR* Folder, const TCHAR* Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Arena/OA/%s/%s.%s"), Folder, Name, Name));
	}
}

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
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_Machinegun"));
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_Machinegun"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_MachinegunFlash"));
	BarrelMesh = OAAsset(TEXT("Weapons/Barrel"), TEXT("SM_W_MachinegunBarrel"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_Machinegun"));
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
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_RocketLauncher"));
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_RocketLauncher"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_RocketLauncherFlash"));
	ProjectileMesh = OAAsset(TEXT("Projectiles"), TEXT("SM_P_Rocket"));
	ExplosionSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Explode_Rocket"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_RocketLauncher"));
}

UArenaWD_Railgun::UArenaWD_Railgun()
{
	DisplayName = NSLOCTEXT("Arena", "Railgun", "Railgun");
	WeaponSlot = 7;
	FireInterval = 1.5f;			// bg_pmove.c:1669
	Damage = 100.0f;				// g_weapon.c:448
	bHitscan = true;
	SpreadHalfAngleDeg = 0.0f;
	HitscanRange = 400000.0f;
	MaxPenetrations = 4;			// MAX_RAIL_HITS, g_weapon.c:434
	AmmoAttribute = UArenaAmmoSet::GetSlugsAttribute();
	ModTag = ArenaGameplayTags::Mod_Railgun;
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_Railgun"));
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_Railgun"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_RailgunFlash"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_Railgun"));
}

UArenaWD_Gauntlet::UArenaWD_Gauntlet()
{
	DisplayName = NSLOCTEXT("Arena", "Gauntlet", "Gauntlet");
	WeaponSlot = 1;
	FireInterval = 0.4f;			// bg_pmove.c:1649
	Damage = 50.0f;					// g_weapon.c:114
	bHitscan = true;
	HitscanRange = 100.0f;			// 32 qu melee reach
	// AmmoAttribute unset = infinite (Q3 ammo -1)
	ModTag = ArenaGameplayTags::Mod_Gauntlet;
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_Gauntlet"));
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_Gauntlet"));
	BarrelMesh = OAAsset(TEXT("Weapons/Barrel"), TEXT("SM_W_GauntletBarrel"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_Gauntlet"));
}

UArenaWD_Shotgun::UArenaWD_Shotgun()
{
	DisplayName = NSLOCTEXT("Arena", "Shotgun", "Shotgun");
	WeaponSlot = 3;
	FireInterval = 1.0f;			// bg_pmove.c:1654
	Damage = 10.0f;					// per pellet (g_weapon.c:263)
	Pellets = 11;					// DEFAULT_SHOTGUN_COUNT (bg_public.h:39)
	bHitscan = true;
	SpreadHalfAngleDeg = 4.89f;		// spread 700 at 8192
	HitscanRange = 400000.0f;
	AmmoAttribute = UArenaAmmoSet::GetShellsAttribute();
	ModTag = ArenaGameplayTags::Mod_Shotgun;
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_Shotgun"));
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_Shotgun"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_ShotgunFlash"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_Shotgun"));
}

UArenaWD_GrenadeLauncher::UArenaWD_GrenadeLauncher()
{
	DisplayName = NSLOCTEXT("Arena", "GrenadeLauncher", "Grenade Launcher");
	WeaponSlot = 4;
	FireInterval = 0.8f;			// bg_pmove.c:1661
	Damage = 100.0f;
	bHitscan = false;
	ProjectileClass = AArenaProjectile::StaticClass();
	ProjectileSpeed = 2187.5f;		// 700 qu/s
	ProjectileLifetime = 15.0f;
	ProjectileGravityScale = 1.0f;	// arcs under the 2500 uu/s^2 world gravity
	bProjectileBounce = true;		// x0.65, rests when slow
	ProjectileFuseTime = 2.5f;		// g_missile.c:562
	SplashDamage = 100.0f;
	SplashRadius = 469.0f;			// 150 qu
	AmmoAttribute = UArenaAmmoSet::GetGrenadesAttribute();
	ModTag = ArenaGameplayTags::Mod_Grenade;
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_GrenadeLauncher"));
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_GrenadeLauncher"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_GrenadeLauncherFlash"));
	ProjectileMesh = OAAsset(TEXT("Projectiles"), TEXT("SM_P_Grenade"));
	ExplosionSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Explode_Rocket"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_GrenadeLauncher"));
}

UArenaWD_LightningGun::UArenaWD_LightningGun()
{
	DisplayName = NSLOCTEXT("Arena", "LightningGun", "Lightning Gun");
	WeaponSlot = 6;
	FireInterval = 0.05f;			// 50ms pulses = 160 dps (bg_pmove.c:1651)
	Damage = 8.0f;					// g_weapon.c:621
	bHitscan = true;
	HitscanRange = 2400.0f;			// LIGHTNING_RANGE 768 qu (bg_public.h:43)
	AmmoAttribute = UArenaAmmoSet::GetLightningAttribute();
	ModTag = ArenaGameplayTags::Mod_Lightning;
	// No per-pulse sound: 20 Hz spam - the looping beam audio comes with the cue pass.
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_LightningGun"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_LightningGunFlash"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_LightningGun"));
}

UArenaWD_PlasmaGun::UArenaWD_PlasmaGun()
{
	DisplayName = NSLOCTEXT("Arena", "PlasmaGun", "Plasma Gun");
	WeaponSlot = 8;
	FireInterval = 0.1f;			// bg_pmove.c:1666
	Damage = 20.0f;					// g_missile.c:531
	bHitscan = false;
	ProjectileClass = AArenaProjectile::StaticClass();
	ProjectileSpeed = 6250.0f;		// 2000 qu/s
	ProjectileLifetime = 10.0f;
	SplashDamage = 15.0f;			// micro-splash: plasma climbing
	SplashRadius = 62.5f;			// 20 qu
	AmmoAttribute = UArenaAmmoSet::GetCellsAttribute();
	ModTag = ArenaGameplayTags::Mod_Plasma;
	FireSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Fire_PlasmaGun"));	// Q3 plays it per shot
	WorldMesh = OAAsset(TEXT("Weapons"), TEXT("SM_W_PlasmaGun"));
	MuzzleFlashMesh = OAAsset(TEXT("Weapons/Flash"), TEXT("SM_X_PlasmaGunFlash"));
	ExplosionSound = OAAsset(TEXT("Sounds/Weapons"), TEXT("S_Explode_Plasma"));
	Icon = OAAsset(TEXT("UI/Icons"), TEXT("T_Icon_W_PlasmaGun"));
}
