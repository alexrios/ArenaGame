// ArenaFramework

#include "Attributes/ArenaAmmoSet.h"

#include "Net/UnrealNetwork.h"

UArenaAmmoSet::UArenaAmmoSet()
{
	InitBullets(0.0f);
	InitShells(0.0f);
	InitGrenades(0.0f);
	InitRockets(0.0f);
	InitLightning(0.0f);
	InitSlugs(0.0f);
	InitCells(0.0f);
	InitBfgAmmo(0.0f);
}

void UArenaAmmoSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Bullets, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Shells, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Grenades, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Rockets, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Lightning, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Slugs, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, Cells, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaAmmoSet, BfgAmmo, COND_None, REPNOTIFY_Always);
}

void UArenaAmmoSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	NewValue = FMath::Clamp(NewValue, 0.0f, AmmoHardCap);
}

void UArenaAmmoSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	NewValue = FMath::Clamp(NewValue, 0.0f, AmmoHardCap);
}

void UArenaAmmoSet::OnRep_Bullets(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Bullets, OldValue);
}

void UArenaAmmoSet::OnRep_Shells(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Shells, OldValue);
}

void UArenaAmmoSet::OnRep_Grenades(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Grenades, OldValue);
}

void UArenaAmmoSet::OnRep_Rockets(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Rockets, OldValue);
}

void UArenaAmmoSet::OnRep_Lightning(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Lightning, OldValue);
}

void UArenaAmmoSet::OnRep_Slugs(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Slugs, OldValue);
}

void UArenaAmmoSet::OnRep_Cells(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, Cells, OldValue);
}

void UArenaAmmoSet::OnRep_BfgAmmo(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaAmmoSet, BfgAmmo, OldValue);
}
