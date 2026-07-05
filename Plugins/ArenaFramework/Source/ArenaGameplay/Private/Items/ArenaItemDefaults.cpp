// ArenaFramework

#include "Items/ArenaItemDefaults.h"

#include "Abilities/ArenaPeriodicEffects.h"
#include "Attributes/ArenaAmmoSet.h"
#include "Weapons/ArenaWeaponDefaults.h"

namespace
{
	const TCHAR* SphereMesh = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* CubeMesh = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* CylinderMesh = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* ConeMesh = TEXT("/Engine/BasicShapes/Cone.Cone");
}

UArenaID_Health25::UArenaID_Health25()
{
	DisplayName = NSLOCTEXT("Arena", "Health25", "25 Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 25.0f;
	StatCap = 100.0f;			// caps at MaxHealth (bg_misc.c:144)
	RespawnSeconds = 35.0f;
	PickupMesh = FSoftObjectPath(SphereMesh);
	BotBaseWeight = 1.0f;
}

UArenaID_Health50::UArenaID_Health50()
{
	DisplayName = NSLOCTEXT("Arena", "Health50", "50 Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 50.0f;
	StatCap = 100.0f;
	RespawnSeconds = 35.0f;
	PickupMesh = FSoftObjectPath(SphereMesh);
	BotBaseWeight = 1.2f;
}

UArenaID_MegaHealth::UArenaID_MegaHealth()
{
	DisplayName = NSLOCTEXT("Arena", "MegaHealth", "Mega Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 100.0f;
	StatCap = 200.0f;			// stacks to 2x max; decay GE (M3) drains it back
	RespawnSeconds = 35.0f;		// RESPAWN_MEGAHEALTH (g_items.c:43)
	PickupMesh = FSoftObjectPath(SphereMesh);
	bGlobalAnnounce = true;
	BotBaseWeight = 2.0f;
}

UArenaID_ArmorShard::UArenaID_ArmorShard()
{
	DisplayName = NSLOCTEXT("Arena", "ArmorShard", "Armor Shard");
	Stat = EArenaPickupStat::Armor;
	Quantity = 5.0f;
	StatCap = 200.0f;
	RespawnSeconds = 25.0f;
	PickupMesh = FSoftObjectPath(CubeMesh);
	BotBaseWeight = 0.4f;
}

UArenaID_YellowArmor::UArenaID_YellowArmor()
{
	DisplayName = NSLOCTEXT("Arena", "YellowArmor", "Yellow Armor");
	Stat = EArenaPickupStat::Armor;
	Quantity = 50.0f;
	StatCap = 200.0f;
	RespawnSeconds = 25.0f;
	PickupMesh = FSoftObjectPath(CubeMesh);
	BotBaseWeight = 1.4f;
}

UArenaID_RedArmor::UArenaID_RedArmor()
{
	DisplayName = NSLOCTEXT("Arena", "RedArmor", "Red Armor");
	Stat = EArenaPickupStat::Armor;
	Quantity = 100.0f;
	StatCap = 200.0f;
	RespawnSeconds = 25.0f;
	PickupMesh = FSoftObjectPath(CubeMesh);
	bGlobalAnnounce = true;
	BotBaseWeight = 2.0f;
}

// --- Ammo boxes (RESPAWN_AMMO 40s; quantities bg_misc.c) ---

namespace
{
	void ConfigureAmmo(UArenaItemDefinition* Item, const FText& Name, const FGameplayAttribute& Attr, float Qty)
	{
		Item->DisplayName = Name;
		Item->AmmoAttribute = Attr;
		Item->Quantity = Qty;
		Item->RespawnSeconds = 40.0f;
		Item->PickupMesh = FSoftObjectPath(CylinderMesh);
		Item->BotBaseWeight = 0.3f;
	}
}

UArenaID_AmmoBullets::UArenaID_AmmoBullets()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoBullets", "Bullets"), UArenaAmmoSet::GetBulletsAttribute(), 50.0f);
}

UArenaID_AmmoShells::UArenaID_AmmoShells()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoShells", "Shells"), UArenaAmmoSet::GetShellsAttribute(), 10.0f);
}

UArenaID_AmmoGrenades::UArenaID_AmmoGrenades()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoGrenades", "Grenades"), UArenaAmmoSet::GetGrenadesAttribute(), 5.0f);
}

UArenaID_AmmoRockets::UArenaID_AmmoRockets()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoRockets", "Rockets"), UArenaAmmoSet::GetRocketsAttribute(), 5.0f);
}

UArenaID_AmmoLightning::UArenaID_AmmoLightning()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoLightning", "Lightning"), UArenaAmmoSet::GetLightningAttribute(), 60.0f);
}

UArenaID_AmmoSlugs::UArenaID_AmmoSlugs()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoSlugs", "Slugs"), UArenaAmmoSet::GetSlugsAttribute(), 10.0f);
}

UArenaID_AmmoCells::UArenaID_AmmoCells()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoCells", "Cells"), UArenaAmmoSet::GetCellsAttribute(), 30.0f);
}

// --- Weapon pickups (g_weaponRespawn 5s FFA) ---

namespace
{
	void ConfigureWeaponPickup(UArenaItemDefinition* Item, const FText& Name, TSubclassOf<UArenaWeaponDefinition> Weapon)
	{
		Item->DisplayName = Name;
		Item->GrantWeapon = Weapon;
		Item->RespawnSeconds = 5.0f;
		Item->PickupMesh = FSoftObjectPath(ConeMesh);
		Item->BotBaseWeight = 1.5f;
	}
}

UArenaID_WeaponShotgun::UArenaID_WeaponShotgun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WShotgun", "Shotgun"), UArenaWD_Shotgun::StaticClass());
}

UArenaID_WeaponGrenadeLauncher::UArenaID_WeaponGrenadeLauncher()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WGrenade", "Grenade Launcher"), UArenaWD_GrenadeLauncher::StaticClass());
}

UArenaID_WeaponRocketLauncher::UArenaID_WeaponRocketLauncher()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WRocket", "Rocket Launcher"), UArenaWD_RocketLauncher::StaticClass());
}

UArenaID_WeaponLightningGun::UArenaID_WeaponLightningGun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WLightning", "Lightning Gun"), UArenaWD_LightningGun::StaticClass());
}

UArenaID_WeaponRailgun::UArenaID_WeaponRailgun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WRailgun", "Railgun"), UArenaWD_Railgun::StaticClass());
}

UArenaID_WeaponPlasmaGun::UArenaID_WeaponPlasmaGun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WPlasma", "Plasma Gun"), UArenaWD_PlasmaGun::StaticClass());
}

// --- Powerups (30s duration GEs; RESPAWN_POWERUP 120s) ---

UArenaID_Quad::UArenaID_Quad()
{
	DisplayName = NSLOCTEXT("Arena", "Quad", "Quad Damage");
	GrantedEffects.Add(UArenaGE_Quad::StaticClass());
	RespawnSeconds = 120.0f;
	PickupMesh = FSoftObjectPath(SphereMesh);
	bGlobalAnnounce = true;
	bDelayedInitialSpawn = true; // TODO(M3+): 45 +/- 15s initial delay
	BotBaseWeight = 3.0f;
}

UArenaID_Haste::UArenaID_Haste()
{
	DisplayName = NSLOCTEXT("Arena", "Haste", "Haste");
	GrantedEffects.Add(UArenaGE_Haste::StaticClass());
	RespawnSeconds = 120.0f;
	PickupMesh = FSoftObjectPath(SphereMesh);
	bGlobalAnnounce = true;
	bDelayedInitialSpawn = true;
	BotBaseWeight = 2.0f;
}

UArenaID_Regen::UArenaID_Regen()
{
	DisplayName = NSLOCTEXT("Arena", "Regen", "Regeneration");
	GrantedEffects.Add(UArenaGE_Regen::StaticClass());
	RespawnSeconds = 120.0f;
	PickupMesh = FSoftObjectPath(SphereMesh);
	bGlobalAnnounce = true;
	bDelayedInitialSpawn = true;
	BotBaseWeight = 2.0f;
}
