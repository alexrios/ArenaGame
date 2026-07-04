// ArenaFramework

#pragma once

#include "Attributes/ArenaAttributeSet.h"
#include "ArenaAmmoSet.generated.h"

/**
 * One attribute per Q3 ammo type (bg_public.h ammo_t). All types hard-cap at 200.
 * Weapon *possession* is granted abilities, not attributes; ammo is a first-class
 * balance quantity modified by pickup GameplayEffects.
 */
UCLASS()
class ARENACORE_API UArenaAmmoSet : public UArenaAttributeSet
{
	GENERATED_BODY()

public:
	UArenaAmmoSet();

	static constexpr float AmmoHardCap = 200.0f;

	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Bullets);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Shells);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Grenades);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Rockets);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Lightning);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Slugs);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, Cells);
	ARENA_ATTRIBUTE_ACCESSORS(UArenaAmmoSet, BfgAmmo);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

protected:
	UFUNCTION()
	void OnRep_Bullets(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Shells(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Grenades(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Rockets(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Lightning(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Slugs(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Cells(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_BfgAmmo(const FGameplayAttributeData& OldValue);

private:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Bullets, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Bullets;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Shells, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Shells;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Grenades, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Grenades;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Rockets, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Rockets;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Lightning, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Lightning;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Slugs, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Slugs;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Cells, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Cells;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BfgAmmo, Category = "Arena|Ammo", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData BfgAmmo;
};
