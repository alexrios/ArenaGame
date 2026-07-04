// ArenaFramework

#include "Items/ArenaItemDefaults.h"

namespace
{
	const TCHAR* SphereMesh = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* CubeMesh = TEXT("/Engine/BasicShapes/Cube.Cube");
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
