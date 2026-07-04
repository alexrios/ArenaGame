// ArenaFramework

#include "Attributes/ArenaCombatSet.h"

#include "Net/UnrealNetwork.h"

UArenaCombatSet::UArenaCombatSet()
{
	InitDamageOutputMultiplier(1.0f);
	InitSpeedMultiplier(1.0f);
}

void UArenaCombatSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UArenaCombatSet, DamageOutputMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaCombatSet, SpeedMultiplier, COND_None, REPNOTIFY_Always);
}

void UArenaCombatSet::OnRep_DamageOutputMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaCombatSet, DamageOutputMultiplier, OldValue);
}

void UArenaCombatSet::OnRep_SpeedMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaCombatSet, SpeedMultiplier, OldValue);
}
