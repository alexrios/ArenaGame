// ArenaFramework

#include "Abilities/ArenaAbilitySystemComponent.h"

UArenaAbilitySystemComponent::UArenaAbilitySystemComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsReplicatedByDefault(true);
	// Mixed: GameplayEffects replicate to the owning client only; tags/cues to everyone.
	ReplicationMode = EGameplayEffectReplicationMode::Mixed;
}
