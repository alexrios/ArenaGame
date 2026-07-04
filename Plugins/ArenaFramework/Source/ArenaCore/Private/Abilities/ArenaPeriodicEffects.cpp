// ArenaFramework

#include "Abilities/ArenaPeriodicEffects.h"

#include "Attributes/ArenaCombatSet.h"
#include "Attributes/ArenaHealthSet.h"

namespace
{
	struct FArenaDecayStatics
	{
		FGameplayEffectAttributeCaptureDefinition HealthDef;
		FGameplayEffectAttributeCaptureDefinition MaxHealthDef;
		FGameplayEffectAttributeCaptureDefinition ArmorDef;

		FArenaDecayStatics()
			: HealthDef(UArenaHealthSet::GetHealthAttribute(), EGameplayEffectAttributeCaptureSource::Target, false)
			, MaxHealthDef(UArenaHealthSet::GetMaxHealthAttribute(), EGameplayEffectAttributeCaptureSource::Target, false)
			, ArmorDef(UArenaHealthSet::GetArmorAttribute(), EGameplayEffectAttributeCaptureSource::Target, false)
		{
		}
	};

	const FArenaDecayStatics& DecayStatics()
	{
		static FArenaDecayStatics Statics;
		return Statics;
	}
}

UArenaDecayExecution::UArenaDecayExecution()
{
	RelevantAttributesToCapture.Add(DecayStatics().HealthDef);
	RelevantAttributesToCapture.Add(DecayStatics().MaxHealthDef);
	RelevantAttributesToCapture.Add(DecayStatics().ArmorDef);
}

void UArenaDecayExecution::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	FAggregatorEvaluateParameters EvaluateParams;

	float Health = 0.0f, MaxHealth = 100.0f, Armor = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DecayStatics().HealthDef, EvaluateParams, Health);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DecayStatics().MaxHealthDef, EvaluateParams, MaxHealth);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DecayStatics().ArmorDef, EvaluateParams, Armor);

	if (Health > MaxHealth)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UArenaHealthSet::GetHealthAttribute(), EGameplayModOp::Additive, -1.0f));
	}
	if (Armor > MaxHealth) // Q3 decays armor above MaxHealth (100), not MaxArmor
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UArenaHealthSet::GetArmorAttribute(), EGameplayModOp::Additive, -1.0f));
	}
}

UArenaGE_OverMaxDecay::UArenaGE_OverMaxDecay()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Period = 1.0f;
	bExecutePeriodicEffectOnApplication = false;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UArenaDecayExecution::StaticClass();
	Executions.Add(Execution);
}

namespace
{
	FGameplayModifierInfo MakeMultiplier(const FGameplayAttribute& Attribute, float Value)
	{
		FGameplayModifierInfo Mod;
		Mod.Attribute = Attribute;
		Mod.ModifierOp = EGameplayModOp::Multiplicitive;
		Mod.ModifierMagnitude = FScalableFloat(Value);
		return Mod;
	}
}

UArenaGE_Quad::UArenaGE_Quad()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(30.0f);
	Modifiers.Add(MakeMultiplier(UArenaCombatSet::GetDamageOutputMultiplierAttribute(), 3.0f));
	// TODO(M3+): Arena.State.Powerup.Quad granted tag + body shell cue.
}

UArenaGE_Haste::UArenaGE_Haste()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(30.0f);
	Modifiers.Add(MakeMultiplier(UArenaCombatSet::GetSpeedMultiplierAttribute(), 1.3f));
}
