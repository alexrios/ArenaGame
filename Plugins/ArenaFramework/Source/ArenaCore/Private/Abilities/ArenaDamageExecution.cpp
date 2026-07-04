// ArenaFramework

#include "Abilities/ArenaDamageExecution.h"

#include "AbilitySystemComponent.h"
#include "ArenaGameplayTags.h"
#include "Attributes/ArenaCombatSet.h"
#include "Attributes/ArenaHealthSet.h"

namespace
{
	struct FArenaDamageStatics
	{
		FGameplayEffectAttributeCaptureDefinition ArmorDef;
		FGameplayEffectAttributeCaptureDefinition DamageOutputMultiplierDef;

		FArenaDamageStatics()
			// Target armor evaluated at execution time; attacker's multiplier snapshot
			// at spec creation = fire time (Quad rockets stay quad even if the powerup
			// expires mid-flight, matching Q3).
			: ArmorDef(UArenaHealthSet::GetArmorAttribute(),
				EGameplayEffectAttributeCaptureSource::Target, false)
			, DamageOutputMultiplierDef(UArenaCombatSet::GetDamageOutputMultiplierAttribute(),
				EGameplayEffectAttributeCaptureSource::Source, true)
		{
		}
	};

	const FArenaDamageStatics& DamageStatics()
	{
		static FArenaDamageStatics Statics;
		return Statics;
	}
}

UArenaDamageExecution::UArenaDamageExecution()
{
	RelevantAttributesToCapture.Add(DamageStatics().ArmorDef);
	RelevantAttributesToCapture.Add(DamageStatics().DamageOutputMultiplierDef);
}

void UArenaDamageExecution::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	FAggregatorEvaluateParameters EvaluateParams;
	EvaluateParams.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParams.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	const FGameplayTagContainer& DamageTags = Spec.GetDynamicAssetTags();
	const bool bNoProtection = DamageTags.HasTag(ArenaGameplayTags::Damage_NoProtection);
	const bool bRadial = DamageTags.HasTag(ArenaGameplayTags::Damage_Radial);
	const bool bEnvironmental = DamageTags.HasTag(ArenaGameplayTags::Damage_Environmental);
	const bool bNoArmor = DamageTags.HasTag(ArenaGameplayTags::Damage_NoArmor);

	float Damage = Spec.GetSetByCallerMagnitude(ArenaGameplayTags::Data_Damage, /*WarnIfNotFound=*/true, 0.0f);

	// Quad: attacker's multiplier, snapshot at fire time.
	float Multiplier = 1.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		DamageStatics().DamageOutputMultiplierDef, EvaluateParams, Multiplier);
	Damage *= FMath::Max(Multiplier, 0.0f);

	if (Damage <= 0.0f)
	{
		return;
	}

	if (!bNoProtection)
	{
		// TODO(M6): team protection - zero damage between teammates when FF is off
		// (knockback still applies; it is handled by the applier before this exec).

		// BattleSuit (g_combat.c:966-974).
		if (EvaluateParams.TargetTags && EvaluateParams.TargetTags->HasTag(ArenaGameplayTags::State_Powerup_BattleSuit))
		{
			if (bRadial)
			{
				return;
			}
			Damage *= 0.5f;
		}

		// Self-damage x0.5 (g_combat.c:990) - after knockback, never for world damage.
		if (!bEnvironmental &&
			ExecutionParams.GetSourceAbilitySystemComponent() == ExecutionParams.GetTargetAbilitySystemComponent())
		{
			Damage *= 0.5f;
		}

		Damage = FMath::Max(Damage, 1.0f);

		// Armor absorbs 2/3, capped by current armor (CheckArmor, g_combat.c:690-719).
		if (!bNoArmor)
		{
			float CurrentArmor = 0.0f;
			ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
				DamageStatics().ArmorDef, EvaluateParams, CurrentArmor);
			CurrentArmor = FMath::Max(CurrentArmor, 0.0f);

			const float Absorbed = FMath::Min(FMath::CeilToFloat(Damage * 0.66f), CurrentArmor);
			if (Absorbed > 0.0f)
			{
				OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
					UArenaHealthSet::GetArmorAttribute(), EGameplayModOp::Additive, -Absorbed));
				Damage -= Absorbed;
			}
		}
	}

	if (Damage > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UArenaHealthSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, Damage));
	}
}
