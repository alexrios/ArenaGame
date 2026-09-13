// ArenaFramework

#pragma once

#include "AIController.h"
#include "ArenaBotController.generated.h"

class AArenaCharacter;
class AArenaPickupSpawner;

/**
 * Bot controller possessing the same AArenaCharacter as players; fires via the
 * same GAS abilities - bots never call damage/spawn directly (the modern
 * equivalent of Q3 bots synthesizing usercmd_t through the player path).
 *
 * Brain: a utility FSM ported from ai_dmnet.c's node machine -
 *   Collect (Seek_LTG/NBG): goal scorer weight x need / distance, avoid timers
 *   Engage  (Battle_Fight): range-band strafing + skill-gated aim/fire
 *   Chase   (Battle_Chase): last-known + velocity extrapolation
 * Skill 1-5 maps to reaction time, aim error, and turn-speed caps
 * (ai_dmq3.c BotAimAtEnemy). Structured for a later StateTree port.
 */
UCLASS()
class ARENAAI_API AArenaBotController : public AAIController
{
	GENERATED_BODY()

public:
	AArenaBotController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// Owns aim while engaging (the default implementation re-points at the
	// path-following focus every tick and would stomp combat aim).
	virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;

	// 1-5 (Q3: I Can Win .. Nightmare).
	UPROPERTY(EditAnywhere, Category = "Arena|Bot", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Skill = 3;

	// Target dummy: stand still, never aim or fire (test-range maps,
	// ?passivebots on the travel URL). Still takes damage and respawns.
	UPROPERTY(EditAnywhere, Category = "Arena|Bot")
	bool bPassive = false;

protected:
	enum class EBotState : uint8 { Collect, Engage, Chase };

	void Think();
	AArenaCharacter* FindVisibleEnemy() const;
	AActor* PickGoal() const;

	// CTF: teammate carrying the enemy flag (nullptr when our own flag is
	// dropped - returning it outranks escorting).
	APawn* FindEscortTarget() const;

	// MoveToActor fails for goals hovering above the navmesh (flags on plinths):
	// project onto nav with a generous vertical extent and move to the point.
	void MoveToGoal(AActor* Goal);
	void UpdateWeaponChoice(float EnemyDistance);
	void UpdateEngage(AArenaCharacter* Enemy, float Now);
	void TryFire(const AArenaCharacter* Enemy, float Now);

	float ReactionTime() const;
	float AimErrorDegrees() const;
	float TurnSpeedDegPerSec() const;

	EBotState State = EBotState::Collect;
	TWeakObjectPtr<AArenaCharacter> Enemy;
	FVector LastKnownEnemyPos = FVector::ZeroVector;
	FVector LastKnownEnemyVel = FVector::ZeroVector;
	float LastSeenTime = -100.0f;
	float FirstSeenTime = -100.0f;
	TWeakObjectPtr<AActor> CurrentGoal;
	TMap<TWeakObjectPtr<AActor>, float> AvoidUntil;
	float NextStrafeTime = 0.0f;
	float EngageStartTime = 0.0f;
	// While set, ignore enemies beyond point-blank and press the objective.
	float ObjectiveFocusUntil = 0.0f;
	FVector CurrentAimError = FVector::ZeroVector;
	float NextAimErrorTime = 0.0f;
	float NextEscortRepathTime = 0.0f;
	// Throttles the Collect-state wander fallback (PickGoal() returned null -
	// nothing collectible reachable right now) so a stubborn navmesh failure
	// re-rolls every few seconds instead of every 0.2s think tick.
	float NextWanderRepathTime = 0.0f;

	FTimerHandle ThinkTimerHandle;
};
