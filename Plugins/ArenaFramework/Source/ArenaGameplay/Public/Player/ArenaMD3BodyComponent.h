// ArenaFramework

#pragma once

#include "Components/SceneComponent.h"
#include "Data/ArenaPlayerModelData.h"
#include "ArenaMD3BodyComponent.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UArenaCharacterMovementComponent;

/**
 * Q3 per-frame sequencer for one MD3 part (legs or torso): converts an
 * elapsed-time-in-anim into the pair of absolute MD3 frame indices to blend
 * between plus the lerp fraction, applying Q3's loop/hold semantics
 * (bg_pmove-equivalent: hold on the last frame when Looping==0, otherwise
 * wrap within the last Looping frames).
 */
USTRUCT()
struct FArenaMD3Sequencer
{
	GENERATED_BODY()

	EArenaMD3Anim Anim = EArenaMD3Anim::LegsIdle;
	float Time = 0.0f;
	bool bHasAnim = false;

	void SetAnim(EArenaMD3Anim NewAnim)
	{
		if (!bHasAnim || NewAnim != Anim)
		{
			Anim = NewAnim;
			Time = 0.0f;
			bHasAnim = true;
		}
	}

	void Tick(float DeltaSeconds) { Time += DeltaSeconds; }

	// Absolute MD3 frame indices (Def.First-relative) to blend, plus the
	// [0,1) lerp fraction from FrameA toward FrameB. Frame-crossing (for
	// footstep timing) is detected by the component comparing FrameA across
	// ticks, not here - this struct only knows elapsed time, not history.
	void GetFrames(const FArenaMD3AnimDef& Def, int32& OutFrameA, int32& OutFrameB, float& OutAlpha) const
	{
		const float Fps = FMath::Max(Def.Fps, 1.0f);
		const float FrameF = Time * Fps;
		const int32 Frame = FMath::FloorToInt(FrameF);
		OutAlpha = FrameF - Frame;

		auto Wrap = [&Def](int32 F) -> int32
		{
			const int32 Num = FMath::Max(Def.Num, 1);
			if (F < Num)
			{
				return F;
			}
			if (Def.Looping > 0)
			{
				return Num - Def.Looping + ((F - Num) % Def.Looping);
			}
			return Num - 1; // hold on last frame
		};

		OutFrameA = Def.First + Wrap(Frame);
		OutFrameB = Def.First + Wrap(Frame + 1);
	}
};

/**
 * Q3 legs animation state, derived every tick from the owning pawn's
 * movement (cg_players-equivalent mapping): idle/walk/run/back/crouch/jump/
 * land. Exposed so callers (bots, debug) can query it.
 */
UENUM(BlueprintType)
enum class EArenaMD3LegsState : uint8
{
	Idle, IdleCrouch, Walk, WalkCrouch, Run, Back, Jump, Land,
};

/**
 * Cosmetic Q3 MD3 body: three child components (Lower skeletal, Upper
 * skeletal attached via tag_torso, Head static attached via tag_head) plus
 * a pure-transform weapon attach point (tag_weapon), all driven by two
 * independent frame sequencers (legs/torso) in C++ - no AnimBP, since tags
 * force per-frame C++ control anyway. Early-outs entirely on dedicated
 * servers (no morph/tag work has gameplay effect - purely visual).
 *
 * Inert without model data: SetModel(nullptr) (the default) leaves the
 * legacy Manny mesh path on ArenaCharacter untouched.
 */
UCLASS(ClassGroup = (Arena), meta = (BlueprintSpawnableComponent))
class ARENAGAMEPLAY_API UArenaMD3BodyComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UArenaMD3BodyComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Spawns/attaches Lower+Upper+Head from ModelData and applies the
	// default skin. Safe to call again to hot-swap models (P1 model select).
	UFUNCTION(BlueprintCallable, Category = "Arena|MD3")
	void SetModel(UArenaPlayerModelData* NewModelData);

	// 0 -> red skin, 1 -> blue skin, anything else -> default.
	UFUNCTION(BlueprintCallable, Category = "Arena|MD3")
	void SetTeamId(int32 NewTeamId);

	// Q3 cgame: kicks the torso into TORSO_ATTACK for the weapon's fire anim -
	// or TORSO_ATTACK2 for the Gauntlet's melee swing (bMelee).
	UFUNCTION(BlueprintCallable, Category = "Arena|MD3")
	void NotifyAttack(bool bMelee = false);

	// Plays a BOTH_DEATH/DEAD anim (no ragdoll for MD3 pawns) and stops legs/
	// torso independence (both play the same death sequencer state).
	UFUNCTION(BlueprintCallable, Category = "Arena|MD3")
	void NotifyDeath(uint8 DeathVariant, bool bGibbed);

	// Q3 EV_PAIN: plays a pain vocal tiered by current health fraction
	// (100/75/50/25), throttled so rapid-fire damage doesn't spam it.
	UFUNCTION(BlueprintCallable, Category = "Arena|MD3")
	void NotifyPain(float HealthFraction);

	// OwnerNoSee toggle on all three parts (view-model convention: you don't
	// see your own body in first person; death flips this off - Q3 death cam).
	UFUNCTION(BlueprintCallable, Category = "Arena|MD3")
	void SetFirstPersonHidden(bool bHidden);

	UFUNCTION(BlueprintPure, Category = "Arena|MD3")
	USceneComponent* GetWeaponAttach() const { return WeaponAttachComp; }

	UFUNCTION(BlueprintPure, Category = "Arena|MD3")
	bool HasValidModel() const { return ModelData != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Arena|MD3")
	EArenaMD3LegsState GetLegsState() const { return LegsState; }

protected:
	// Overridable footstep hook (A1 wires real audio here) - called at the
	// half-cycle boundaries of WALK/RUN/BACK, matching Q3's footstep timing.
	virtual void PlayFootstep();

	EArenaMD3LegsState DeriveLegsState() const;
	static EArenaMD3Anim LegsStateToAnim(EArenaMD3LegsState State);

	void TickSequencers(float DeltaTime);
	void ApplyMorphs(USkeletalMeshComponent* Comp, int32 FrameA, int32 FrameB, float Alpha);
	void ApplyTagTransform(USceneComponent* Child, const FArenaMD3TagTrack& Track, int32 FrameA, int32 FrameB, float Alpha, bool bApplyTagScale = true) const;
	void RefreshSkinVariant();

	// P2: hurls ~8 SM_Gib_* meshes outward with physics + a splat sound.
	// Cosmetic only - each client independently randomizes mesh/direction,
	// same per-machine-randomness policy as the rest of NotifyDeath.
	void SpawnGibs() const;

	UPROPERTY()
	TObjectPtr<UArenaPlayerModelData> ModelData;

	UPROPERTY(VisibleAnywhere, Category = "Arena|Rig")
	TObjectPtr<USkeletalMeshComponent> RigComp;

	UPROPERTY(VisibleAnywhere, Category = "Arena|MD3")
	TObjectPtr<USkeletalMeshComponent> LowerComp;

	UPROPERTY(VisibleAnywhere, Category = "Arena|MD3")
	TObjectPtr<USkeletalMeshComponent> UpperComp;

	UPROPERTY(VisibleAnywhere, Category = "Arena|MD3")
	TObjectPtr<UStaticMeshComponent> HeadComp;

	// Weapon components (ArenaCharacter's ThirdPersonWeaponMesh) attach here;
	// pure transform, no mesh of its own.
	UPROPERTY(VisibleAnywhere, Category = "Arena|MD3")
	TObjectPtr<USceneComponent> WeaponAttachComp;

	UPROPERTY(Transient)
	TWeakObjectPtr<UArenaCharacterMovementComponent> CachedMovement;

	FArenaMD3Sequencer LegsSeq;
	FArenaMD3Sequencer TorsoSeq;
	int32 LastLegsFrameA = -1;

	int32 TeamId = -1;
	bool bDead = false;
	float AimPitch = 0.0f;
	bool bFirstPersonHidden = false;

	// Pain-vocal spam guard (Q3-style: rapid machine-gun hits shouldn't
	// retrigger a new pain sound every tick).
	float LastPainSoundTime = -100.0f;
	static constexpr float PainSoundCooldownSeconds = 0.6f;

	EArenaMD3LegsState LegsState = EArenaMD3LegsState::Idle;

	// Torso reverts to TORSO_STAND once the current attack/gesture anim has
	// played out (Time since NotifyAttack exceeds the anim's duration).
	float TorsoOverrideEndTime = -1.0f;

	// LEGS_LAND: held briefly right after touchdown (falling -> grounded),
	// same override-window pattern as TorsoOverrideEndTime. Cleared early if
	// the character jumps again before it expires.
	float LegsLandOverrideEndTime = -1.0f;
	bool bWasFalling = false;

	// Below this ground speed (uu/s), legs go idle rather than walk.
	UPROPERTY(EditDefaultsOnly, Category = "Arena|MD3")
	float IdleSpeedThreshold = 20.0f;

	// Above this ground speed, legs run instead of walk (Q3 doesn't split by
	// speed - the run/walk toggle is a fixed key in Q3; ArenaFramework has no
	// separate walk-toggle input, so this stands in for one).
	UPROPERTY(EditDefaultsOnly, Category = "Arena|MD3")
	float RunSpeedThreshold = 500.0f;

	// |dot(Velocity, Forward)| below -this fraction of speed counts as moving
	// backward (LEGS_BACK) rather than turning while walking forward/strafing.
	UPROPERTY(EditDefaultsOnly, Category = "Arena|MD3")
	float BackwardDotThreshold = 0.5f;
};
