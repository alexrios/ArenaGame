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

	UPROPERTY(ReplicatedUsing = OnRep_TeamId, BlueprintReadOnly, Category = "Arena|Team")
	uint8 TeamId = 255;

	// Server: sets TeamId and notifies local listeners immediately - OnRep
	// only fires for REMOTE replication, not the authoritative host's own
	// view (same reason bDead's server-side path calls PlayDeathEffects()
	// directly rather than relying solely on OnRep_Dead).
	void SetTeamId(uint8 NewTeamId);

	UFUNCTION()
	void OnRep_TeamId();

	bool IsSameTeam(const AArenaPlayerState* Other) const
	{
		return Other && TeamId != NoTeam && TeamId == Other->TeamId;
	}

	//~IArenaTeamAgentInterface
	virtual uint8 GetArenaTeamId() const override { return TeamId; }

	// OA body model key (e.g. "sarge") - UArenaGameUserSettings::PlayerModel
	// for human players, round-robin assigned for bots (ArenaBotSubsystem).
	UPROPERTY(ReplicatedUsing = OnRep_CharacterModel, BlueprintReadOnly, Category = "Arena|Character")
	FName CharacterModel = TEXT("sarge");

	void SetCharacterModel(FName NewModel);

	UFUNCTION()
	void OnRep_CharacterModel();

	// Fires on CharacterModel or TeamId change (replicated or local
	// server-authoritative set) - ArenaCharacter listens to refresh its MD3
	// body's model/skin, including late join and mid-match team change.
	FSimpleMulticastDelegate OnCharacterInfoChanged;

	// Server-only: award tracking (Excellent = 2 kills < 3s).
	float LastKillTime = -100.0f;

	// Duel rotation order: the two lowest indices play, the rest wait (-1 = unassigned).
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Arena|Duel")
	int32 DuelQueueIndex = -1;

	const UArenaHealthSet* GetHealthSet() const { return HealthSet; }
	const UArenaCombatSet* GetCombatSet() const { return CombatSet; }
	const UArenaAmmoSet* GetAmmoSet() const { return AmmoSet; }

	/**
	 * Server: reset attributes for a fresh life. Q3 spawns at MaxHealth+25
	 * (decays back to 100 via the periodic decay GE), armor 0, MG 100, and all
	 * duration GEs (powerups) stripped.
	 *
	 * Deliberately imperative rather than a "GE_Arena_Reset" gameplay effect:
	 * this is server-only life INITIALIZATION, not gameplay-time mutation - an
	 * instant GE with Override modifiers would add SetByCaller plumbing purely
	 * for ceremony (Lyra initializes attributes directly the same way).
	 */
	void ResetSpawnAttributes();

	// Server-only: where this player last died (Q3 spawn selection avoids it).
	FVector LastDeathLocation = FVector::ZeroVector;
	bool bHasDeathLocation = false;

	// Server-only: set by ArenaBotSubsystem for target-dummy bots (?passivebots).
	// Spawn selection routes these onto PlayerStarts tagged "PassiveBot".
	bool bPassiveBot = false;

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
