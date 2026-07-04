// ArenaFramework

#include "Player/ArenaPlayerState.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Attributes/ArenaHealthSet.h"
#include "Attributes/ArenaCombatSet.h"
#include "Attributes/ArenaAmmoSet.h"

AArenaPlayerState::AArenaPlayerState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UArenaAbilitySystemComponent>(TEXT("AbilitySystemComponent"));

	HealthSet = CreateDefaultSubobject<UArenaHealthSet>(TEXT("HealthSet"));
	CombatSet = CreateDefaultSubobject<UArenaCombatSet>(TEXT("CombatSet"));
	AmmoSet = CreateDefaultSubobject<UArenaAmmoSet>(TEXT("AmmoSet"));

	// PlayerState defaults to 1 Hz updates - far too slow for GAS-owned gameplay state.
	SetNetUpdateFrequency(30.0f);
}

UAbilitySystemComponent* AArenaPlayerState::GetAbilitySystemComponent() const
{
	return GetArenaAbilitySystemComponent();
}
