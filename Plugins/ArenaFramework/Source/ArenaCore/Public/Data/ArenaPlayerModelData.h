// ArenaFramework

#pragma once

#include "Engine/DataAsset.h"
#include "ArenaPlayerModelData.generated.h"

class USkeletalMesh;
class UAnimSequence;
class UStaticMesh;
class UMaterialInterface;
class UTexture2D;

/**
 * Q3's 25 named MD3 animations (animation.cfg row order - see md3_lib.py
 * ANIM_NAMES, the single source of truth both sides must agree on).
 */
UENUM(BlueprintType)
enum class EArenaMD3Anim : uint8
{
	BothDeath1, BothDead1, BothDeath2, BothDead2, BothDeath3, BothDead3,
	TorsoGesture, TorsoAttack, TorsoAttack2, TorsoDrop, TorsoRaise, TorsoStand, TorsoStand2,
	LegsWalkCr, LegsWalk, LegsRun, LegsBack, LegsSwim,
	LegsJump, LegsLand, LegsJumpB, LegsLandB, LegsIdle, LegsIdleCr, LegsTurn,
};

/**
 * One animation.cfg row (already frame-offset-corrected for LEGS_* by
 * md3_lib.parse_animation_cfg - First indexes directly into the owning
 * part's frame range).
 */
USTRUCT(BlueprintType)
struct FArenaMD3AnimDef
{
	GENERATED_BODY()

	// EditAnywhere (not EditDefaultsOnly): these structs are constructed as
	// loose instances by ImportOAAssets.py before being assigned into the
	// owning data asset's map/array properties - EditDefaultsOnly struct
	// members reject edits on an instance with no outer CDO.
	UPROPERTY(EditAnywhere, Category = "Anim")
	int32 First = 0;

	UPROPERTY(EditAnywhere, Category = "Anim")
	int32 Num = 1;

	// Frames to loop over once the animation has played through (0 = hold
	// on the last frame, e.g. deaths/jumps).
	UPROPERTY(EditAnywhere, Category = "Anim")
	int32 Looping = 0;

	UPROPERTY(EditAnywhere, Category = "Anim")
	float Fps = 15.0f;
};

/**
 * Per-frame attachment transform for one MD3 tag (tag_torso/tag_head/
 * tag_weapon), already converted to final UE space (md3_lib.tag_to_ue) -
 * index i is the transform to use when the owning part is showing frame i.
 * Scale matters: several OA models bake a genuine non-1.0 uniform scale
 * into tag_weapon (and, for a couple of models, tag_head) - see
 * PLAN_OA_INTEGRATION.md.
 */
USTRUCT(BlueprintType)
struct FArenaMD3TagTrack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Tags")
	TArray<FTransform> Frames;
};

/**
 * One skin variant (default/red/blue): per-part material lists, indexed the
 * same order as the imported mesh's own material slots (both sides derive
 * that order from MD3 surface order - stage_oa_assets.py's md3_to_gltf
 * primitive order for Lower/Upper, write_obj group order for Head).
 */
USTRUCT(BlueprintType)
struct FArenaMD3SkinVariant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Skin")
	FName Variant;

	UPROPERTY(EditAnywhere, Category = "Skin")
	TArray<TObjectPtr<UMaterialInterface>> LowerMaterials;

	UPROPERTY(EditAnywhere, Category = "Skin")
	TArray<TObjectPtr<UMaterialInterface>> UpperMaterials;

	UPROPERTY(EditAnywhere, Category = "Skin")
	TArray<TObjectPtr<UMaterialInterface>> HeadMaterials;
};

/**
 * One OA player body (sarge/angelyss/major/...): the two skeletal MD3 parts
 * (glTF morph-target bake, see md3_to_gltf.py) plus the static head, the
 * corrected animation table, tag tracks for part/weapon attachment, and
 * skin variants. Consumed by UArenaMD3BodyComponent, which owns all frame
 * timing/blending in C++ (no AnimBP - tags force C++ to own it anyway).
 */
UCLASS(BlueprintType, Const)
class ARENACORE_API UArenaPlayerModelData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("ArenaPlayerModel"), GetFName());
	}

	// Safe lookup; returns a default-constructed (First=0,Num=1) def if Anim
	// isn't in the map, so a missing entry degrades to a held single frame
	// rather than an out-of-range crash.
	const FArenaMD3AnimDef& GetAnimDef(EArenaMD3Anim Anim) const;

	const FArenaMD3SkinVariant* FindSkinVariant(FName Variant) const;

	// Resolves a model key (e.g. "sarge", any case) to its PMD_<Model> data
	// asset at /Game/Arena/OA/Players/<Model>/PMD_<Model> - the exact naming
	// ImportOAAssets.py uses (dest = f'{ROOT}/Players/{model.capitalize()}').
	// Returns nullptr if the asset doesn't exist (e.g. model not batch-imported
	// yet - caller should fall back to a known-good default such as "sarge").
	static UArenaPlayerModelData* LoadForModel(FName ModelKey);

	UPROPERTY(EditDefaultsOnly, Category = "Model")
	FName ModelName;

	// "m"/"f"/"n" from animation.cfg (cosmetic - pain/death voice pitch in Q3).
	UPROPERTY(EditDefaultsOnly, Category = "Model")
	FName Sex;

	// Optional native skeletal presentation. Other models retain the MD3 path.
	UPROPERTY(EditDefaultsOnly, Category = "Rig")
	TSoftObjectPtr<USkeletalMesh> RiggedMesh;

	// Lowest authored sole per lower-body frame; aligns the native rig with crouching capsules.
	UPROPERTY(EditDefaultsOnly, Category = "Rig")
	TArray<float> RigFootHeights;

	UPROPERTY(EditDefaultsOnly, Category = "Rig")
	float RigGroundOffset = 0;


	UPROPERTY(EditDefaultsOnly, Category = "Rig")
	TSoftObjectPtr<UAnimSequence> LowerBoneAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Rig")
	TSoftObjectPtr<UAnimSequence> UpperBoneAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Meshes")
	TSoftObjectPtr<USkeletalMesh> LowerMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Meshes")
	TSoftObjectPtr<USkeletalMesh> UpperMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Meshes")
	TSoftObjectPtr<UStaticMesh> HeadMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Anim")
	TMap<EArenaMD3Anim, FArenaMD3AnimDef> Anims;

	UPROPERTY(EditDefaultsOnly, Category = "Tags")
	FArenaMD3TagTrack TagTorso;

	UPROPERTY(EditDefaultsOnly, Category = "Tags")
	FArenaMD3TagTrack TagHead;

	UPROPERTY(EditDefaultsOnly, Category = "Tags")
	FArenaMD3TagTrack TagWeapon;

	UPROPERTY(EditDefaultsOnly, Category = "Skin")
	TArray<FArenaMD3SkinVariant> Skins;

	// Footstep sound-set key (e.g. "boot", "mech") - resolved to actual
	// USoundBase soft paths by the (future) footstep subsystem, not here.
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	FName FootstepClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSoftObjectPtr<UTexture2D> Icon;
};
