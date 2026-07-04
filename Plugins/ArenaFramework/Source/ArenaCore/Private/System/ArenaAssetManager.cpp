// ArenaFramework

#include "System/ArenaAssetManager.h"

#include "AbilitySystemGlobals.h"

UArenaAssetManager& UArenaAssetManager::Get()
{
	check(GEngine);
	UArenaAssetManager* Singleton = Cast<UArenaAssetManager>(GEngine->AssetManager);
	check(Singleton);
	return *Singleton;
}

void UArenaAssetManager::StartInitialLoading()
{
	Super::StartInitialLoading();

	// Required before any ability system use (target data, global tables).
	UAbilitySystemGlobals::Get().InitGlobalData();
}
