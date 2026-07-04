// ArenaFramework

#pragma once

#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "ArenaPlayerState.generated.h"

class UArenaAbilitySystemComponent;
class UArenaHealthSet;
class UArenaCombatSet;
class UArenaAmmoSet;

/**
 * PlayerState for players and bots. Owns the ability system component and
 * attribute sets so they survive respawns (Q3 clientPersistant_t analog).
 * Bots get one too via AArenaBotController::bWantsPlayerState.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AArenaPlayerState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintCallable, Category = "Arena|PlayerState")
	UArenaAbilitySystemComponent* GetArenaAbilitySystemComponent() const { return AbilitySystemComponent; }

	const UArenaHealthSet* GetHealthSet() const { return HealthSet; }
	const UArenaCombatSet* GetCombatSet() const { return CombatSet; }
	const UArenaAmmoSet* GetAmmoSet() const { return AmmoSet; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Arena|PlayerState")
	TObjectPtr<UArenaAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<const UArenaHealthSet> HealthSet;

	UPROPERTY()
	TObjectPtr<const UArenaCombatSet> CombatSet;

	UPROPERTY()
	TObjectPtr<const UArenaAmmoSet> AmmoSet;
};
