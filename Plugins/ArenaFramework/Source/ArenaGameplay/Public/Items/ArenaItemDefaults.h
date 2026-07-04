// ArenaFramework

#pragma once

#include "Data/ArenaItemDefinition.h"
#include "ArenaItemDefaults.generated.h"

/**
 * Q3 item economy as C++ CDO definitions (bg_misc.c quantities, g_items.c:39-44
 * respawn times). DataAssets can subclass/override later.
 */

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
