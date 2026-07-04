// ArenaFramework

#pragma once

#include "AbilitySystemComponent.h"
#include "ArenaAbilitySystemComponent.generated.h"

/**
 * Ability system component for all Arena pawns (players and bots).
 * Lives on AArenaPlayerState so it survives respawns; re-initialized to the
 * new avatar on possess/respawn.
 */
UCLASS()
class ARENACORE_API UArenaAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UArenaAbilitySystemComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
