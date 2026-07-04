// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "ArenaModeDefinition.generated.h"

class AGameModeBase;
class UArenaPawnData;

/**
 * Data-driven mode selection (the deliberate substitute for Lyra Experiences):
 * game mode class, pawn data, and match rule defaults. Resolved by
 * AArenaGameMode::InitGame from the travel URL / map settings.
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaModeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("ArenaMode"), GetFName());
	}

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, Category = "Mode")
	TSoftClassPtr<AGameModeBase> GameModeClass;

	UPROPERTY(EditDefaultsOnly, Category = "Mode")
	TObjectPtr<UArenaPawnData> DefaultPawnData = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	int32 FragLimit = 20;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	int32 CaptureLimit = 8;

	// Minutes; 0 = no time limit (Q3 default).
	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	int32 TimeLimitMinutes = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	int32 TeamCount = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	bool bFriendlyFire = false;

	// Q3: 5s FFA, 30s team modes.
	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	float WeaponRespawnSeconds = 5.0f;
};
