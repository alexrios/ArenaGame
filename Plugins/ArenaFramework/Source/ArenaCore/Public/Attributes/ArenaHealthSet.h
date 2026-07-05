// ArenaFramework

#pragma once

#include "Attributes/ArenaAttributeSet.h"
#include "ArenaHealthSet.generated.h"

/**
 * Health and armor, modeled on Q3's rules:
 *  - Health clamps to [0 .. 2 x MaxHealth] (MegaHealth stacks to 200).
 *  - Armor clamps to [0 .. MaxArmor] (hard cap 200 = 2 x MaxHealth).
 *  - Values above MaxHealth decay -1/s via a periodic GameplayEffect (g_active.c:456-466).
 *  - IncomingDamage is a meta attribute written by the damage execution; converted
 *    to Health/Armor changes in PostGameplayEffectExecute (M2).
 */
UCLASS()
class ARENACORE_API UArenaHealthSet : public UArenaAttributeSet
{
	GENERATED_BODY()

public:
	UArenaHealthSet();

	ARENA_ATTRIBUTE_ACCESSORS(UArenaHealthSet, Health);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaHealthSet, MaxHealth);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaHealthSet, Armor);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaHealthSet, MaxArmor);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaHealthSet, IncomingDamage);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	// Server-only: fired once when Health reaches 0. Instigator/causer from the
	// killing effect context; the character/game mode drive death + scoring off this.
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FArenaOutOfHealthDelegate,
		AActor* /*EffectInstigator*/, AActor* /*EffectCauser*/, const FGameplayEffectSpec& /*Spec*/);
	mutable FArenaOutOfHealthDelegate OnOutOfHealth;

	// Server-only: any damage landed (drives the attacker's hit-confirm, Q3 EV_HIT).
	DECLARE_MULTICAST_DELEGATE_TwoParams(FArenaDamagedDelegate, AActor* /*EffectInstigator*/, float /*Damage*/);
	mutable FArenaDamagedDelegate OnDamageTaken;

	// Respawn attribute resets bypass the GE pipeline (direct base sets), so the
	// death latch is cleared explicitly. Replaced by GE_Arena_Reset later.
	void ResetSpawnState() const { bOutOfHealth = false; }

	// True when the killing blow overkilled past GIB_HEALTH -40 (g_combat.c).
	// Valid during/after the OnOutOfHealth broadcast for that death.
	bool WasLastDeathGib() const { return bLastDeathWasGib; }

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Armor(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxArmor(const FGameplayAttributeData& OldValue);

	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

private:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Arena|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Arena|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxHealth;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Armor, Category = "Arena|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Armor;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxArmor, Category = "Arena|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxArmor;

	// Meta attribute: damage funnel written by the damage execution. Never replicated.
	UPROPERTY(BlueprintReadOnly, Category = "Arena|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData IncomingDamage;

	// Guards OnOutOfHealth against double-fire; reset when health rises above 0 (respawn).
	mutable bool bOutOfHealth = false;

	mutable bool bLastDeathWasGib = false;
};
