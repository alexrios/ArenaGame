// ArenaFramework

#pragma once

#include "Data/ArenaItemDefinition.h"
#include "ArenaItemDefaults.generated.h"

/**
 * Q3 item economy as C++ CDO definitions (bg_misc.c quantities, g_items.c:39-44
 * respawn times). DataAssets can subclass/override later.
 */

UCLASS()
class ARENAGAMEPLAY_API UArenaID_Health5 : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_Health5();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_Health25 : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_Health25();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_Health50 : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_Health50();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_MegaHealth : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_MegaHealth();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_ArmorShard : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_ArmorShard();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_YellowArmor : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_YellowArmor();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_RedArmor : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_RedArmor();
};

// --- Ammo boxes (40s respawn, quantities from bg_misc.c) ---

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoBullets : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoBullets();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoShells : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoShells();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoGrenades : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoGrenades();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoRockets : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoRockets();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoLightning : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoLightning();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoSlugs : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoSlugs();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_AmmoCells : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_AmmoCells();
};

// --- Weapon pickups (5s FFA respawn) ---

UCLASS()
class ARENAGAMEPLAY_API UArenaID_WeaponShotgun : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_WeaponShotgun();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_WeaponGrenadeLauncher : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_WeaponGrenadeLauncher();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_WeaponRocketLauncher : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_WeaponRocketLauncher();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_WeaponLightningGun : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_WeaponLightningGun();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_WeaponRailgun : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_WeaponRailgun();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_WeaponPlasmaGun : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_WeaponPlasmaGun();
};

// --- Powerups (30s duration, 120s respawn) ---

UCLASS()
class ARENAGAMEPLAY_API UArenaID_Quad : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_Quad();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_Haste : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_Haste();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaID_Regen : public UArenaItemDefinition
{
	GENERATED_BODY()
public:
	UArenaID_Regen();
};
