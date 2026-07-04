// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ArenaInputConfig.generated.h"

class UInputAction;

/** Pairs an Enhanced Input action with the gameplay tag it drives. */
USTRUCT(BlueprintType)
struct FArenaInputAction
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TObjectPtr<const UInputAction> InputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "Arena.Input"))
	FGameplayTag InputTag;
};

/**
 * Maps input actions to gameplay tags (Lyra's InputConfig pattern, reimplemented small).
 * Native actions (move/look/jump) are bound directly; ability actions route into the
 * ability system by tag.
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	const UInputAction* FindNativeInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound = true) const;
	const UInputAction* FindAbilityInputActionForTag(const FGameplayTag& InputTag, bool bLogNotFound = true) const;

	// Bound directly to handler functions (move/look/jump/crouch).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (TitleProperty = "InputTag"))
	TArray<FArenaInputAction> NativeInputActions;

	// Routed to the ability system as input-tag press/release events (fire/switch).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (TitleProperty = "InputTag"))
	TArray<FArenaInputAction> AbilityInputActions;
};
