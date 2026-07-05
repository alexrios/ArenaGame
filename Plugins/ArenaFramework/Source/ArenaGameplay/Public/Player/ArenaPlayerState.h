// ArenaFramework

#pragma once

#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "ArenaTeamAgentInterface.h"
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
class ARENAGAMEPLAY_API AArenaPlayerState : public APlayerState, public IAbilitySystemInterface, public IArenaTeamAgentInterface
{
	GENERATED_BODY()

public:
	AArenaPlayerState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintCallable, Category = "Arena|PlayerState")
	UArenaAbilitySystemComponent* GetArenaAbilitySystemComponent() const { return AbilitySystemComponent; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Match stats. Score (frags, Q3 PERS_SCORE) uses APlayerState::Score.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Score")
	int32 Kills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Score")
	int32 Deaths = 0;

	// 0 = Red, 1 = Blue, 255 = none (FFA).
	static constexpr uint8 NoTeam = 255;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Team")
	uint8 TeamId = 255;

	bool IsSameTeam(const AArenaPlayerState* Other) const
	{
		return Other && TeamId != NoTeam && TeamId == Other->TeamId;
	}

	//~IArenaTeamAgentInterface
	virtual uint8 GetArenaTeamId() const override { return TeamId; }

	// Server-only: award tracking (Excellent = 2 kills < 3s).
	float LastKillTime = -100.0f;

	const UArenaHealthSet* GetHealthSet() const { return HealthSet; }
	const UArenaCombatSet* GetCombatSet() const { return CombatSet; }
	const UArenaAmmoSet* GetAmmoSet() const { return AmmoSet; }

	/**
	 * Server: reset attributes for a fresh life. Q3 spawns at MaxHealth+25
	 * (decays back to 100 once the periodic decay GE lands in M3), armor 0.
	 * TODO(M2b): replace with GE_Arena_Reset so it goes through the GE pipeline.
	 */
	void ResetSpawnAttributes();

	// Server-only: where this player last died (Q3 spawn selection avoids it).
	FVector LastDeathLocation = FVector::ZeroVector;
	bool bHasDeathLocation = false;

private:
	bool bDecayApplied = false;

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
