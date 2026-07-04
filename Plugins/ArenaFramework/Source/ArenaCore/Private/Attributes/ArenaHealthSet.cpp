// ArenaFramework

#include "Attributes/ArenaHealthSet.h"

#include "Net/UnrealNetwork.h"

UArenaHealthSet::UArenaHealthSet()
{
	InitHealth(100.0f);
	InitMaxHealth(100.0f);
	InitArmor(0.0f);
	InitMaxArmor(200.0f);
	InitIncomingDamage(0.0f);
}

void UArenaHealthSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UArenaHealthSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaHealthSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaHealthSet, Armor, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UArenaHealthSet, MaxArmor, COND_None, REPNOTIFY_Always);
}

void UArenaHealthSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UArenaHealthSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UArenaHealthSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		// Q3: health can stack to 2x max (MegaHealth, spawn bonus), decays back via periodic GE.
		NewValue = FMath::Clamp(NewValue, 0.0f, 2.0f * GetMaxHealth());
	}
	else if (Attribute == GetArmorAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxArmor());
	}
	else if (Attribute == GetMaxHealthAttribute() || Attribute == GetMaxArmorAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
}

void UArenaHealthSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaHealthSet, Health, OldValue);
}

void UArenaHealthSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaHealthSet, MaxHealth, OldValue);
}

void UArenaHealthSet::OnRep_Armor(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaHealthSet, Armor, OldValue);
}

void UArenaHealthSet::OnRep_MaxArmor(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UArenaHealthSet, MaxArmor, OldValue);
}
