// ArenaFramework

#include "Abilities/ArenaDamageEffects.h"

#include "AbilitySystemComponent.h"
#include "Abilities/ArenaDamageExecution.h"
#include "ArenaGameplayTags.h"
#include "Attributes/ArenaCombatSet.h"
#include "GameFramework/Character.h"
#include "Movement/ArenaCharacterMovementComponent.h"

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

void UArenaCombatStatics::ComputeKnockback(const FVector& Direction, float Damage, FVector& OutVelocity, float& OutLockoutSeconds)
{
	const float Knockback = FMath::Min(Damage, 200.0f);
	OutVelocity = Direction.GetSafeNormal() * 15.625f * Knockback;
	OutLockoutSeconds = FMath::Clamp(2.0f * Knockback, 50.0f, 200.0f) / 1000.0f;
}

void UArenaCombatStatics::ApplyKnockback(AActor* Victim, const FVector& Direction, float Damage)
{
	const ACharacter* Character = Cast<ACharacter>(Victim);
	if (!Character || Damage <= 0.0f)
	{
		return;
	}

	UArenaCharacterMovementComponent* MoveComp =
		Cast<UArenaCharacterMovementComponent>(Character->GetCharacterMovement());
	if (!MoveComp)
	{
		return;
	}

	FVector Velocity;
	float LockoutSeconds;
	ComputeKnockback(Direction, Damage, Velocity, LockoutSeconds);

	MoveComp->AddArenaImpulse(Velocity, /*bReplaceVelocity=*/false, LockoutSeconds);
}

float UArenaCombatStatics::GetDamageOutputMultiplier(const UAbilitySystemComponent* SourceASC)
{
	return SourceASC
		? SourceASC->GetNumericAttribute(UArenaCombatSet::GetDamageOutputMultiplierAttribute())
		: 1.0f;
}
