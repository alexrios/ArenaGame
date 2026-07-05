// ArenaFramework

#pragma once

#include "Components/ActorComponent.h"
#include "ArenaWeaponComponent.generated.h"

class UArenaWeaponDefinition;

/**
 * Owned weapons + current selection + refire gate. Q3 carries every weapon
 * simultaneously; possession is this list, ammo is attributes. Definitions are
 * CDOs of UArenaWeaponDefinition subclasses (assets can override later).
 * Switch lockout timers (0.2s/0.25s) land with the switch ability in M3.
 */
UCLASS(ClassGroup = (Arena), meta = (BlueprintSpawnableComponent))
class ARENAGAMEPLAY_API UArenaWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UArenaWeaponComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const UArenaWeaponDefinition* GetCurrentWeapon() const;

	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void SelectNextWeapon();

	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void SelectPrevWeapon();

	// Refire gate (Q3 addTime; Haste divides the interval by the SpeedMultiplier).
	bool CanFire() const;
	void NotifyFired();

	// Out-of-ammo trigger pull: 0.5s lockout + autoswitch to the best weapon
	// with ammo (bg_pmove.c:1634 + CG_OutOfAmmoChange).
	void NotifyDryFire();

	// Server: grant a weapon (map pickup). Auto-equips it (cg_autoswitch default).
	void AddWeapon(TSubclassOf<UArenaWeaponDefinition> WeaponClass, bool bAutoEquip = true);
	bool HasWeapon(TSubclassOf<UArenaWeaponDefinition> WeaponClass) const;

	// Bot/utility access: owned list + direct equip by class.
	const TArray<TSubclassOf<UArenaWeaponDefinition>>& GetWeapons() const { return Weapons; }
	void EquipWeapon(TSubclassOf<UArenaWeaponDefinition> WeaponClass);

	// Spawn loadout (Q3: Gauntlet + Machinegun).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Weapons")
	TArray<TSubclassOf<UArenaWeaponDefinition>> DefaultWeapons;

	// Fires on every machine whenever the equipped weapon (or the owned list)
	// changes - cosmetic listeners (hand meshes, HUD) refresh from it.
	FSimpleMulticastDelegate OnCurrentWeaponChanged;

protected:
	virtual void BeginPlay() override;

	// Owned weapons at runtime, sorted by WeaponSlot (Q3 weapon order).
	UPROPERTY(ReplicatedUsing = OnRep_CurrentWeapon)
	TArray<TSubclassOf<UArenaWeaponDefinition>> Weapons;
	UFUNCTION(Server, Reliable)
	void ServerSetWeaponIndex(int32 NewIndex);

	void SetWeaponIndex(int32 NewIndex);

	// Q3-accurate switch lockout: PutDownTime (old weapon) + RaiseTime (new
	// weapon) before firing is allowed again (V1 - was previously unenforced).
	void ApplySwitchLockout(int32 OldIndex, int32 NewIndex);

	UFUNCTION()
	void OnRep_CurrentWeapon();

	UPROPERTY(ReplicatedUsing = OnRep_CurrentWeapon)
	int32 CurrentWeaponIndex = 0;

	float LastFireTime = -1000.0f;
	float FireLockedUntil = -1.0f;
};
