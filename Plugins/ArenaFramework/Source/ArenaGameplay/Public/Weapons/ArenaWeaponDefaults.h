// ArenaFramework

#pragma once

#include "Data/ArenaWeaponDefinition.h"
#include "ArenaWeaponDefaults.generated.h"

/**
 * The Q3 roster as C++ CDO definitions (values from the extracted spec:
 * g_weapon.c / g_missile.c / bg_pmove.c timings, 1 qu = 3.125 uu).
 * DataAssets can subclass/override these later without code changes.
 */

UCLASS()
class ARENAGAMEPLAY_API UArenaWD_Machinegun : public UArenaWeaponDefinition
{
	GENERATED_BODY()
public:
	UArenaWD_Machinegun();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaWD_RocketLauncher : public UArenaWeaponDefinition
{
	GENERATED_BODY()
public:
	UArenaWD_RocketLauncher();
};

UCLASS()
class ARENAGAMEPLAY_API UArenaWD_Railgun : public UArenaWeaponDefinition
{
	GENERATED_BODY()
public:
	UArenaWD_Railgun();
};
