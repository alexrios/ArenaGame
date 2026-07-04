// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "ArenaPawnData.generated.h"

class APawn;
class UArenaAbilitySet;
class UArenaInputConfig;

/**
 * Everything needed to spawn and equip a pawn for a mode: class, default ability
 * sets (movement/weapon abilities, passive effects), and input config.
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaPawnData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("ArenaPawnData"), GetFName());
	}

	UPROPERTY(EditDefaultsOnly, Category = "Pawn")
	TSubclassOf<APawn> PawnClass = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TObjectPtr<UArenaAbilitySet>> AbilitySets;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UArenaInputConfig> InputConfig = nullptr;
};
