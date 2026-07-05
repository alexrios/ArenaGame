// ArenaFramework

#include "Attributes/ArenaHealthSet.h"

#include "GameplayEffectExtension.h"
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

void UArenaHealthSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float Damage = GetIncomingDamage();
		SetIncomingDamage(0.0f);

		if (Damage > 0.0f)
		{
			const float RawHealth = GetHealth() - Damage; // pre-clamp, for the gib check
			SetHealth(FMath::Clamp(RawHealth, 0.0f, 2.0f * GetMaxHealth()));
			OnDamageTaken.Broadcast(Data.EffectSpec.GetEffectContext().GetOriginalInstigator(), Damage);

			if (GetHealth() <= 0.0f && !bOutOfHealth)
			{
				bLastDeathWasGib = RawHealth <= -40.0f; // GIB_HEALTH, g_combat.c
				bOutOfHealth = true;
				const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetEffectContext();
				OnOutOfHealth.Broadcast(
					Context.GetOriginalInstigator(), Context.GetEffectCauser(), Data.EffectSpec);
			}
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		if (GetHealth() > 0.0f)
		{
			bOutOfHealth = false; // revived/respawned
		}
	}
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
