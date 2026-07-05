// ArenaFramework

#include "Items/ArenaItemDefaults.h"

#include "Abilities/ArenaPeriodicEffects.h"
#include "Attributes/ArenaAmmoSet.h"
#include "Weapons/ArenaWeaponDefaults.h"

// OpenArena-derived meshes, imported by Tools/ImportOAAssets.py (GPLv2 content,
// kept out of the plugin: content lives in the project's /Game/Arena/OA tree).
namespace
{
	FSoftObjectPath OAMesh(const TCHAR* Folder, const TCHAR* Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Arena/OA/%s/%s.%s"), Folder, Name, Name));
	}
}

UArenaID_Health5::UArenaID_Health5()
{
	DisplayName = NSLOCTEXT("Arena", "Health5", "5 Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 5.0f;
	StatCap = 100.0f;			// caps at MaxHealth (bg_misc.c:144)
	RespawnSeconds = 35.0f;
	PickupMesh = OAMesh(TEXT("Health"), TEXT("SM_H_SmallCross"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_H_Small"));
	BotBaseWeight = 0.5f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_HealthS"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

UArenaID_Health25::UArenaID_Health25()
{
	DisplayName = NSLOCTEXT("Arena", "Health25", "25 Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 25.0f;
	StatCap = 100.0f;			// caps at MaxHealth (bg_misc.c:144)
	RespawnSeconds = 35.0f;
	PickupMesh = OAMesh(TEXT("Health"), TEXT("SM_H_MediumCross"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_H_Small"));
	BotBaseWeight = 1.0f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_HealthS"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

UArenaID_Health50::UArenaID_Health50()
{
	DisplayName = NSLOCTEXT("Arena", "Health50", "50 Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 50.0f;
	StatCap = 100.0f;
	RespawnSeconds = 35.0f;
	PickupMesh = OAMesh(TEXT("Health"), TEXT("SM_H_LargeCross"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_H_Medium"));
	BotBaseWeight = 1.2f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_HealthM"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

UArenaID_MegaHealth::UArenaID_MegaHealth()
{
	DisplayName = NSLOCTEXT("Arena", "MegaHealth", "Mega Health");
	Stat = EArenaPickupStat::Health;
	Quantity = 100.0f;
	StatCap = 200.0f;			// stacks to 2x max; decay GE (M3) drains it back
	RespawnSeconds = 35.0f;		// RESPAWN_MEGAHEALTH (g_items.c:43)
	PickupMesh = OAMesh(TEXT("Health"), TEXT("SM_H_MegaCross"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_H_Mega"));
	bGlobalAnnounce = true;
	BotBaseWeight = 2.0f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Mega"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

UArenaID_ArmorShard::UArenaID_ArmorShard()
{
	DisplayName = NSLOCTEXT("Arena", "ArmorShard", "Armor Shard");
	Stat = EArenaPickupStat::Armor;
	Quantity = 5.0f;
	StatCap = 200.0f;
	RespawnSeconds = 25.0f;
	PickupMesh = OAMesh(TEXT("Armor"), TEXT("SM_AR_Shard"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_AR_Shard"));
	BotBaseWeight = 0.4f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Armor"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

UArenaID_YellowArmor::UArenaID_YellowArmor()
{
	DisplayName = NSLOCTEXT("Arena", "YellowArmor", "Yellow Armor");
	Stat = EArenaPickupStat::Armor;
	Quantity = 50.0f;
	StatCap = 200.0f;
	RespawnSeconds = 25.0f;
	PickupMesh = OAMesh(TEXT("Armor"), TEXT("SM_AR_Yellow"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_AR_Yellow"));
	BotBaseWeight = 1.4f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Armor"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

UArenaID_RedArmor::UArenaID_RedArmor()
{
	DisplayName = NSLOCTEXT("Arena", "RedArmor", "Red Armor");
	Stat = EArenaPickupStat::Armor;
	Quantity = 100.0f;
	StatCap = 200.0f;
	RespawnSeconds = 25.0f;
	PickupMesh = OAMesh(TEXT("Armor"), TEXT("SM_AR_Red"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_AR_Red"));
	bGlobalAnnounce = true;
	BotBaseWeight = 2.0f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Armor"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
}

// --- Ammo boxes (RESPAWN_AMMO 40s; quantities bg_misc.c) ---

namespace
{
	void ConfigureAmmo(UArenaItemDefinition* Item, const FText& Name, const FGameplayAttribute& Attr, float Qty,
		const TCHAR* MeshName, const TCHAR* IconName)
	{
		Item->DisplayName = Name;
		Item->AmmoAttribute = Attr;
		Item->Quantity = Qty;
		Item->RespawnSeconds = 40.0f;
		Item->PickupMesh = OAMesh(TEXT("Ammo"), MeshName);
		Item->Icon = OAMesh(TEXT("UI/Icons"), IconName);
		Item->PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Ammo"));
		Item->RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
		Item->BotBaseWeight = 0.3f;
	}
}

UArenaID_AmmoBullets::UArenaID_AmmoBullets()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoBullets", "Bullets"), UArenaAmmoSet::GetBulletsAttribute(), 50.0f, TEXT("SM_A_Bullets"), TEXT("T_Icon_A_Bullets"));
}

UArenaID_AmmoShells::UArenaID_AmmoShells()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoShells", "Shells"), UArenaAmmoSet::GetShellsAttribute(), 10.0f, TEXT("SM_A_Shells"), TEXT("T_Icon_A_Shells"));
}

UArenaID_AmmoGrenades::UArenaID_AmmoGrenades()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoGrenades", "Grenades"), UArenaAmmoSet::GetGrenadesAttribute(), 5.0f, TEXT("SM_A_Grenades"), TEXT("T_Icon_A_Grenades"));
}

UArenaID_AmmoRockets::UArenaID_AmmoRockets()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoRockets", "Rockets"), UArenaAmmoSet::GetRocketsAttribute(), 5.0f, TEXT("SM_A_Rockets"), TEXT("T_Icon_A_Rockets"));
}

UArenaID_AmmoLightning::UArenaID_AmmoLightning()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoLightning", "Lightning"), UArenaAmmoSet::GetLightningAttribute(), 60.0f, TEXT("SM_A_Lightning"), TEXT("T_Icon_A_Lightning"));
}

UArenaID_AmmoSlugs::UArenaID_AmmoSlugs()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoSlugs", "Slugs"), UArenaAmmoSet::GetSlugsAttribute(), 10.0f, TEXT("SM_A_Slugs"), TEXT("T_Icon_A_Slugs"));
}

UArenaID_AmmoCells::UArenaID_AmmoCells()
{
	ConfigureAmmo(this, NSLOCTEXT("Arena", "AmmoCells", "Cells"), UArenaAmmoSet::GetCellsAttribute(), 30.0f, TEXT("SM_A_Cells"), TEXT("T_Icon_A_Cells"));
}

// --- Weapon pickups (g_weaponRespawn 5s FFA) ---

namespace
{
	void ConfigureWeaponPickup(UArenaItemDefinition* Item, const FText& Name, TSubclassOf<UArenaWeaponDefinition> Weapon,
		const TCHAR* MeshName, const TCHAR* IconName)
	{
		Item->DisplayName = Name;
		Item->GrantWeapon = Weapon;
		Item->RespawnSeconds = 5.0f;
		Item->PickupMesh = OAMesh(TEXT("Weapons"), MeshName);
		Item->Icon = OAMesh(TEXT("UI/Icons"), IconName);
		Item->PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Weapon"));
		Item->RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Item"));
		Item->BotBaseWeight = 1.5f;
	}
}

UArenaID_WeaponShotgun::UArenaID_WeaponShotgun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WShotgun", "Shotgun"), UArenaWD_Shotgun::StaticClass(), TEXT("SM_W_Shotgun"), TEXT("T_Icon_W_Shotgun"));
}

UArenaID_WeaponGrenadeLauncher::UArenaID_WeaponGrenadeLauncher()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WGrenade", "Grenade Launcher"), UArenaWD_GrenadeLauncher::StaticClass(), TEXT("SM_W_GrenadeLauncher"), TEXT("T_Icon_W_GrenadeLauncher"));
}

UArenaID_WeaponRocketLauncher::UArenaID_WeaponRocketLauncher()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WRocket", "Rocket Launcher"), UArenaWD_RocketLauncher::StaticClass(), TEXT("SM_W_RocketLauncher"), TEXT("T_Icon_W_RocketLauncher"));
}

UArenaID_WeaponLightningGun::UArenaID_WeaponLightningGun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WLightning", "Lightning Gun"), UArenaWD_LightningGun::StaticClass(), TEXT("SM_W_LightningGun"), TEXT("T_Icon_W_LightningGun"));
}

UArenaID_WeaponRailgun::UArenaID_WeaponRailgun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WRailgun", "Railgun"), UArenaWD_Railgun::StaticClass(), TEXT("SM_W_Railgun"), TEXT("T_Icon_W_Railgun"));
}

UArenaID_WeaponPlasmaGun::UArenaID_WeaponPlasmaGun()
{
	ConfigureWeaponPickup(this, NSLOCTEXT("Arena", "WPlasma", "Plasma Gun"), UArenaWD_PlasmaGun::StaticClass(), TEXT("SM_W_PlasmaGun"), TEXT("T_Icon_W_PlasmaGun"));
}

// --- Powerups (30s duration GEs; RESPAWN_POWERUP 120s) ---

UArenaID_Quad::UArenaID_Quad()
{
	DisplayName = NSLOCTEXT("Arena", "Quad", "Quad Damage");
	GrantedEffects.Add(UArenaGE_Quad::StaticClass());
	RespawnSeconds = 120.0f;
	PickupMesh = OAMesh(TEXT("Powerups"), TEXT("SM_PU_Quad"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_PU_Quad"));
	bGlobalAnnounce = true;
	bDelayedInitialSpawn = true; // TODO(M3+): 45 +/- 15s initial delay
	BotBaseWeight = 3.0f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Quad"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Powerup"));
}

UArenaID_Haste::UArenaID_Haste()
{
	DisplayName = NSLOCTEXT("Arena", "Haste", "Haste");
	GrantedEffects.Add(UArenaGE_Haste::StaticClass());
	RespawnSeconds = 120.0f;
	PickupMesh = OAMesh(TEXT("Powerups"), TEXT("SM_PU_Haste"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_PU_Haste"));
	bGlobalAnnounce = true;
	bDelayedInitialSpawn = true;
	BotBaseWeight = 2.0f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Haste"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Powerup"));
}

UArenaID_Regen::UArenaID_Regen()
{
	DisplayName = NSLOCTEXT("Arena", "Regen", "Regeneration");
	GrantedEffects.Add(UArenaGE_Regen::StaticClass());
	RespawnSeconds = 120.0f;
	PickupMesh = OAMesh(TEXT("Powerups"), TEXT("SM_PU_Regen"));
	Icon = OAMesh(TEXT("UI/Icons"), TEXT("T_Icon_PU_Regen"));
	bGlobalAnnounce = true;
	bDelayedInitialSpawn = true;
	BotBaseWeight = 2.0f;
	PickupSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Pickup_Regen"));
	RespawnSound = OAMesh(TEXT("Sounds/Items"), TEXT("S_Respawn_Powerup"));
}
