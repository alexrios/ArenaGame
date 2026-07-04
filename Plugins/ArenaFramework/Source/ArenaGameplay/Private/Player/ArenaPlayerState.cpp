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

void AArenaPlayerState::ResetSpawnAttributes()
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return;
	}

	AbilitySystemComponent->SetNumericAttributeBase(
		UArenaHealthSet::GetMaxHealthAttribute(), 100.0f);
	AbilitySystemComponent->SetNumericAttributeBase(
		UArenaHealthSet::GetHealthAttribute(), 125.0f); // g_client.c: maxhealth + 25
	AbilitySystemComponent->SetNumericAttributeBase(
		UArenaHealthSet::GetArmorAttribute(), 0.0f);

	// Q3 spawn loadout: MG 100 rounds. Rockets/slugs are a temporary test loadout
	// until weapon/ammo pickups land (M2b) - Q3 spawns with MG + Gauntlet only.
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetBulletsAttribute(), 100.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetRocketsAttribute(), 10.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetSlugsAttribute(), 10.0f);

	HealthSet->ResetSpawnState();
}
