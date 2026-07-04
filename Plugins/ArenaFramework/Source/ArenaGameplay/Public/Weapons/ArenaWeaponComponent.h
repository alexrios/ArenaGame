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

	// Refire gate: shared by predicted client and authoritative server checks.
	bool CanFire() const;
	void NotifyFired();

	// Weapons granted at spawn until pickups land (M2b/M3).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|Weapons")
	TArray<TSubclassOf<UArenaWeaponDefinition>> DefaultWeapons;

protected:
	UFUNCTION(Server, Reliable)
	void ServerSetWeaponIndex(int32 NewIndex);

	void SetWeaponIndex(int32 NewIndex);

	UPROPERTY(Replicated)
	int32 CurrentWeaponIndex = 0;

	float LastFireTime = -1000.0f;
};
