// ArenaFramework

#pragma once

#include "Abilities/GameplayAbility.h"
#include "ArenaGameplayAbility.generated.h"

/**
 * Base class for all Arena gameplay abilities.
 */
UCLASS(Abstract)
class ARENACORE_API UArenaGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UArenaGameplayAbility(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
