// ArenaFramework

#pragma once

#include "Engine/AssetManager.h"
#include "ArenaAssetManager.generated.h"

/**
 * Asset manager for Arena: registers primary asset types (ArenaWeapon, ArenaItem,
 * ArenaMode, ArenaPawnData) and initializes GAS global data.
 * Configured via [/Script/Engine.Engine] AssetManagerClassName.
 */
UCLASS()
class ARENACORE_API UArenaAssetManager : public UAssetManager
{
	GENERATED_BODY()

public:
	static UArenaAssetManager& Get();

protected:
	virtual void StartInitialLoading() override;
};
