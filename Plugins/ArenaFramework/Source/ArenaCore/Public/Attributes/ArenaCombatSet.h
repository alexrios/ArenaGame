// ArenaFramework

#pragma once

#include "Attributes/ArenaAttributeSet.h"
#include "ArenaCombatSet.generated.h"

/**
 * Combat modifiers captured by the damage execution and movement component:
 *  - DamageOutputMultiplier: 1.0 base; Quad applies x3 (g_quadfactor).
 *  - SpeedMultiplier: 1.0 base; Haste applies x1.3 (g_active.c:851).
 */
UCLASS()
class ARENACORE_API UArenaCombatSet : public UArenaAttributeSet
{
	GENERATED_BODY()

public:
	UArenaCombatSet();

	ARENA_ATTRIBUTE_ACCESSORS(UArenaCombatSet, DamageOutputMultiplier);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaCombatSet, SpeedMultiplier);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_DamageOutputMultiplier(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_SpeedMultiplier(const FGameplayAttributeData& OldValue);

private:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_DamageOutputMultiplier, Category = "Arena|Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData DamageOutputMultiplier;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_SpeedMultiplier, Category = "Arena|Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData SpeedMultiplier;
};
