// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ArenaAbilitySet.generated.h"

class UArenaGameplayAbility;
class UGameplayEffect;
class UAttributeSet;

/** An ability to grant, optionally bound to an input tag. */
USTRUCT(BlueprintType)
struct FArenaAbilitySet_GameplayAbility
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UArenaGameplayAbility> Ability = nullptr;

	UPROPERTY(EditDefaultsOnly)
	int32 AbilityLevel = 1;

	UPROPERTY(EditDefaultsOnly, meta = (Categories = "Arena.Input"))
	FGameplayTag InputTag;
};

/** A gameplay effect to apply on grant (e.g. the 1 Hz over-max decay tick). */
USTRUCT(BlueprintType)
struct FArenaAbilitySet_GameplayEffect
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> GameplayEffect = nullptr;

	UPROPERTY(EditDefaultsOnly)
	float EffectLevel = 1.0f;
};

/**
 * A named bundle of abilities and effects granted together (Lyra's AbilitySet pattern).
 * Referenced by pawn data / mode definitions; granting/tracking lands in M2.
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaAbilitySet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Abilities", meta = (TitleProperty = "Ability"))
	TArray<FArenaAbilitySet_GameplayAbility> GrantedGameplayAbilities;

	UPROPERTY(EditDefaultsOnly, Category = "Effects", meta = (TitleProperty = "GameplayEffect"))
	TArray<FArenaAbilitySet_GameplayEffect> GrantedGameplayEffects;
};
