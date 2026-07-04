// ArenaFramework

#include "Abilities/ArenaDamageEffects.h"

#include "AbilitySystemComponent.h"
#include "Abilities/ArenaDamageExecution.h"
#include "ArenaGameplayTags.h"

UArenaGE_Damage::UArenaGE_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UArenaDamageExecution::StaticClass();
	Executions.Add(Execution);
}

void UArenaCombatStatics::ApplyArenaDamage(
	UAbilitySystemComponent* TargetASC,
	UAbilitySystemComponent* SourceASC,
	float Damage,
	FGameplayTag ModTag,
	const FGameplayTagContainer& ExtraTags)
{
	if (!TargetASC || Damage <= 0.0f)
	{
		return;
	}

	// World damage sources have no ASC of their own: build the spec on the target
	// and mark it Environmental so self-damage halving/knockback rules skip it.
	UAbilitySystemComponent* EffectiveSource = SourceASC ? SourceASC : TargetASC;

	FGameplayEffectContextHandle Context = EffectiveSource->MakeEffectContext();
	Context.AddInstigator(EffectiveSource->GetOwnerActor(), EffectiveSource->GetAvatarActor());

	FGameplayEffectSpecHandle SpecHandle =
		EffectiveSource->MakeOutgoingSpec(UArenaGE_Damage::StaticClass(), 1.0f, Context);
	if (!SpecHandle.IsValid())
	{
		return;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(ArenaGameplayTags::Data_Damage, Damage);
	if (ModTag.IsValid())
	{
		SpecHandle.Data->AddDynamicAssetTag(ModTag);
	}
	if (!SourceASC)
	{
		SpecHandle.Data->AddDynamicAssetTag(ArenaGameplayTags::Damage_Environmental);
	}
	SpecHandle.Data->AppendDynamicAssetTags(ExtraTags);

	EffectiveSource->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data, TargetASC);
}
