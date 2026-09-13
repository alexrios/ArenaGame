// ArenaFramework

#include "Player/ArenaMD3BodyComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Animation/MorphTarget.h"
#include "Animation/AnimSequence.h"
#include "Player/ArenaRigAnimInstance.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Audio/ArenaAudio.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarNativeRig(TEXT("Arena.Visual.NativeRig"), 1,
		TEXT("Use native skeletal player rigs when available. Applies on the next model load; 0 selects the legacy MD3 fallback for comparison."));
	// OA voice/footstep files use a capitalized model/class key
	// ("Sarge", "Boot") while ModelData/FootstepClass store it lowercase -
	// same capitalize-first-letter convention as
	// UArenaPlayerModelData::LoadForModel.
	FString CapitalizeFirst(FName Key)
	{
		FString Str = Key.ToString();
		if (!Str.IsEmpty())
		{
			Str[0] = FChar::ToUpper(Str[0]);
		}
		return Str;
	}
}

UArenaMD3BodyComponent::UArenaMD3BodyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(false); // purely cosmetic, derived from already-replicated movement/state

	RigComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ArenaRig"));
	RigComp->SetupAttachment(this);
	RigComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RigComp->SetCastShadow(true);
	RigComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	RigComp->AddTickPrerequisiteComponent(this);

	LowerComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MD3Lower"));
	LowerComp->SetupAttachment(this);
	LowerComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LowerComp->SetCastShadow(true);
	// Morph weights are authored here before the mesh pose refresh, even offscreen.
	// Skin Cache must also be enabled in renderer settings: it avoids the legacy
	// morph double-buffer path that asserted during the visual audit.
	LowerComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	LowerComp->SkinCacheUsage.Add(ESkinCacheUsage::Enabled);
	LowerComp->AddTickPrerequisiteComponent(this);

	UpperComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MD3Upper"));
	UpperComp->SetupAttachment(LowerComp);
	UpperComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UpperComp->SetCastShadow(true);
	UpperComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	UpperComp->SkinCacheUsage.Add(ESkinCacheUsage::Enabled);
	UpperComp->AddTickPrerequisiteComponent(this);

	HeadComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MD3Head"));
	HeadComp->SetupAttachment(UpperComp);
	HeadComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadComp->SetCastShadow(true);

	WeaponAttachComp = CreateDefaultSubobject<USceneComponent>(TEXT("MD3WeaponAttach"));
	WeaponAttachComp->SetupAttachment(UpperComp);
}

void UArenaMD3BodyComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner()))
	{
		CachedMovement = Cast<UArenaCharacterMovementComponent>(OwnerCharacter->GetCharacterMovement());
		if (CachedMovement.IsValid()) AddTickPrerequisiteComponent(CachedMovement.Get());
	}

	// Cosmetic only - nothing here has gameplay effect, so dedicated servers
	// (which never render) skip all of it.
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
	}
	else if (ModelData)
	{
		// Placed previews serialize their model, but animation instances and clips
		// are transient. Rebind them when entering a loaded or duplicated world.
		SetModel(ModelData);
	}
}

void UArenaMD3BodyComponent::SetModel(UArenaPlayerModelData* NewModelData)
{
	// A new mesh must never inherit morph names/weights or motion history from the previous model.
	LowerComp->ClearMorphTargets();
	UpperComp->ClearMorphTargets();
	LowerComp->ClearMotionVector();
	UpperComp->ClearMotionVector();
	RigComp->SetSkeletalMesh(nullptr);
	RigComp->EmptyOverrideMaterials();
	RigComp->ClearMotionVector();
	RigComp->SetAnimInstanceClass(nullptr);
	WeaponAttachComp->AttachToComponent(UpperComp, FAttachmentTransformRules::KeepRelativeTransform);
	ModelData = NewModelData;
	if (!ModelData)
	{
		LowerComp->SetSkeletalMesh(nullptr);
		UpperComp->SetSkeletalMesh(nullptr);
		HeadComp->SetStaticMesh(nullptr);
		return;
	}

	LowerComp->SetSkeletalMesh(nullptr);
	UpperComp->SetSkeletalMesh(nullptr);
	HeadComp->SetStaticMesh(nullptr);

	if (USkeletalMesh* RigMesh = CVarNativeRig.GetValueOnGameThread()!=0 ? ModelData->RiggedMesh.LoadSynchronous() : nullptr)
	{
		UAnimSequence* LowerAnim = ModelData->LowerBoneAnimation.LoadSynchronous();
		UAnimSequence* UpperAnim = ModelData->UpperBoneAnimation.LoadSynchronous();
		if (LowerAnim && UpperAnim)
		{
			RigComp->SetSkeletalMesh(RigMesh);
			RigComp->SetAnimInstanceClass(UArenaRigAnimInstance::StaticClass());
			if (auto* Rig = Cast<UArenaRigAnimInstance>(RigComp->GetAnimInstance()))
			{
				Rig->LowerAnimation = LowerAnim; Rig->UpperAnimation = UpperAnim;
			}
			LowerComp->SetSkeletalMesh(nullptr); UpperComp->SetSkeletalMesh(nullptr); HeadComp->SetStaticMesh(nullptr);
			WeaponAttachComp->AttachToComponent(RigComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
			WeaponAttachComp->SetRelativeTransform(FTransform::Identity);
		}
	}
	if (!RigComp->GetSkeletalMeshAsset())
	{
		LowerComp->SetSkeletalMesh(ModelData->LowerMesh.LoadSynchronous());
		// Angelyss/Neko author the whole body in Lower; Upper is only a tag frame.
		// Keep its scene attachment without creating an invalid empty render LOD.
		const FArenaMD3SkinVariant* DefaultSkin = ModelData->FindSkinVariant(TEXT("default"));
		UpperComp->SetSkeletalMesh(DefaultSkin && DefaultSkin->UpperMaterials.IsEmpty()
			? nullptr : ModelData->UpperMesh.LoadSynchronous());
		HeadComp->SetStaticMesh(ModelData->HeadMesh.LoadSynchronous());
	}
	RigComp->SetRelativeLocation(FVector(0,0,ModelData->RigGroundOffset));
	RigComp->SetVisibility(true);
	RigComp->SetOwnerNoSee(bFirstPersonHidden);
	LegsSeq = FArenaMD3Sequencer();
	TorsoSeq = FArenaMD3Sequencer();
	LastLegsFrameA = -1;
	LegsLandOverrideEndTime = -1.f;
	bWasFalling = false;
	bDead = false;
	AimPitch = 0.0f;
	LowerComp->SetVisibility(true);
	UpperComp->SetVisibility(true);
	HeadComp->SetVisibility(true);
	TorsoOverrideEndTime = -1.0f;

	RefreshSkinVariant();
}

void UArenaMD3BodyComponent::SetTeamId(int32 NewTeamId)
{
	TeamId = NewTeamId;
	RefreshSkinVariant();
}

void UArenaMD3BodyComponent::RefreshSkinVariant()
{
	if (!ModelData)
	{
		return;
	}
	const FName VariantName = (TeamId == 0) ? FName(TEXT("red")) : (TeamId == 1) ? FName(TEXT("blue")) : FName(TEXT("default"));
	const FArenaMD3SkinVariant* Variant = ModelData->FindSkinVariant(VariantName);
	if (!Variant)
	{
		Variant = ModelData->FindSkinVariant(FName(TEXT("default")));
	}
	if (!Variant)
	{
		return;
	}
	if (RigComp->GetSkeletalMeshAsset())
	{
		int32 Slot = 0;
		for (const auto* Materials : { &Variant->LowerMaterials, &Variant->UpperMaterials, &Variant->HeadMaterials })
			for (UMaterialInterface* Material : *Materials) RigComp->SetMaterial(Slot++, Material);
	}
	for (int32 i = 0; i < Variant->LowerMaterials.Num(); ++i)
	{
		LowerComp->SetMaterial(i, Variant->LowerMaterials[i]);
	}
	for (int32 i = 0; i < Variant->UpperMaterials.Num(); ++i)
	{
		UpperComp->SetMaterial(i, Variant->UpperMaterials[i]);
	}
	for (int32 i = 0; i < Variant->HeadMaterials.Num(); ++i)
	{
		HeadComp->SetMaterial(i, Variant->HeadMaterials[i]);
	}
}

void UArenaMD3BodyComponent::NotifyAttack(bool bMelee)
{
	if (!ModelData || bDead)
	{
		return;
	}
	const EArenaMD3Anim Anim = bMelee ? EArenaMD3Anim::TorsoAttack2 : EArenaMD3Anim::TorsoAttack;
	TorsoSeq.SetAnim(Anim);
	const FArenaMD3AnimDef& Def = ModelData->GetAnimDef(Anim);
	TorsoOverrideEndTime = GetWorld()->GetTimeSeconds() + (Def.Num / FMath::Max(Def.Fps, 1.0f));
}

void UArenaMD3BodyComponent::NotifyDeath(uint8 DeathVariant, bool bGibbed)
{
	if (!ModelData)
	{
		return;
	}
	bDead = true;

	static const EArenaMD3Anim DeathAnims[3] =
	{
		EArenaMD3Anim::BothDeath1, EArenaMD3Anim::BothDeath2, EArenaMD3Anim::BothDeath3,
	};
	const EArenaMD3Anim DeathAnim = DeathAnims[DeathVariant % 3];
	LegsSeq.SetAnim(DeathAnim);
	TorsoSeq.SetAnim(DeathAnim);

	// Gibbed corpses vanish immediately (P2 gib meshes) - no lingering death
	// vocal for a body that's no longer there.
	if (!bGibbed)
	{
		const FString Model = CapitalizeFirst(ModelData->ModelName);
		const int32 Variant = (DeathVariant % 3) + 1;
		const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Sounds/Voices/%s/S_Voice_%s_death%d.S_Voice_%s_death%d"),
			*Model, *Model, Variant, *Model, Variant);
		if (USoundBase* Sound = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad()))
		{
			ArenaAudio::PlayWorld(this, Sound, GetOwner()->GetActorLocation());
		}
	}

	if (bGibbed)
	{
		RigComp->SetVisibility(false, true);
		LowerComp->SetVisibility(false, true);
		UpperComp->SetVisibility(false, true);
		HeadComp->SetVisibility(false, true);
		SpawnGibs();
	}
}

void UArenaMD3BodyComponent::SpawnGibs() const
{
	static const TCHAR* GibNames[] =
	{
		TEXT("SM_Gib_Abdomen"), TEXT("SM_Gib_Arm"), TEXT("SM_Gib_Brain"), TEXT("SM_Gib_Chest"),
		TEXT("SM_Gib_Fist"), TEXT("SM_Gib_Foot"), TEXT("SM_Gib_Forearm"), TEXT("SM_Gib_Intestine"),
		TEXT("SM_Gib_Intestines"), TEXT("SM_Gib_Leg"), TEXT("SM_Gib_Skull"),
	};
	static constexpr int32 NumGibs = 8;

	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}
	const FVector Origin = Owner->GetActorLocation();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 NumSpawned = 0;
	for (int32 i = 0; i < NumGibs; ++i)
	{
		const TCHAR* Name = GibNames[FMath::RandRange(0, UE_ARRAY_COUNT(GibNames) - 1)];
		const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Gibs/%s.%s"), Name, Name);
		UStaticMesh* Mesh = Cast<UStaticMesh>(FSoftObjectPath(Path).TryLoad());
		if (!Mesh)
		{
			continue;
		}

		const FRotator SpawnRotation(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);
		AStaticMeshActor* Gib = World->SpawnActor<AStaticMeshActor>(Origin, SpawnRotation, SpawnParams);
		if (!Gib)
		{
			continue;
		}

		UStaticMeshComponent* Comp = Gib->GetStaticMeshComponent();
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionProfileName(TEXT("PhysicsActor"));
		Comp->SetSimulatePhysics(true);

		// Upward-outward cone (Q3-style burst), not a full sphere - keeps
		// gibs from immediately flying downward into the floor.
		const FRotator BurstDir(FMath::FRandRange(20.0f, 70.0f), FMath::FRandRange(0.0f, 360.0f), 0.0f);
		const float Speed = FMath::FRandRange(800.0f, 1400.0f);
		Comp->SetPhysicsLinearVelocity(BurstDir.Vector() * Speed);
		Comp->SetAngularDamping(0.3f);

		Gib->SetLifeSpan(8.0f);
		++NumSpawned;
	}

	static const FSoftObjectPath GibSplatSoundPath(TEXT("/Game/Arena/OA/Sounds/Footsteps/S_GibSplat.S_GibSplat"));
	if (USoundBase* Sound = Cast<USoundBase>(GibSplatSoundPath.TryLoad()))
	{
		ArenaAudio::PlayWorld(World, Sound, Origin);
	}

	UE_LOG(LogTemp, Log, TEXT("[Arena] gibbed: spawned %d/%d debris pieces for %s"),
		NumSpawned, NumGibs, *Owner->GetName());
}

void UArenaMD3BodyComponent::SetFirstPersonHidden(bool bHidden)
{
	bFirstPersonHidden = bHidden;
	RigComp->SetOwnerNoSee(bHidden);
	LowerComp->SetOwnerNoSee(bHidden);
	UpperComp->SetOwnerNoSee(bHidden);
	HeadComp->SetOwnerNoSee(bHidden);
}

EArenaMD3Anim UArenaMD3BodyComponent::LegsStateToAnim(EArenaMD3LegsState State)
{
	switch (State)
	{
		case EArenaMD3LegsState::Idle: return EArenaMD3Anim::LegsIdle;
		case EArenaMD3LegsState::IdleCrouch: return EArenaMD3Anim::LegsIdleCr;
		case EArenaMD3LegsState::Walk: return EArenaMD3Anim::LegsWalk;
		case EArenaMD3LegsState::WalkCrouch: return EArenaMD3Anim::LegsWalkCr;
		case EArenaMD3LegsState::Run: return EArenaMD3Anim::LegsRun;
		case EArenaMD3LegsState::Back: return EArenaMD3Anim::LegsBack;
		case EArenaMD3LegsState::Jump: return EArenaMD3Anim::LegsJump;
		case EArenaMD3LegsState::Land: return EArenaMD3Anim::LegsLand;
		default: return EArenaMD3Anim::LegsIdle;
	}
}

EArenaMD3LegsState UArenaMD3BodyComponent::DeriveLegsState() const
{
	const UArenaCharacterMovementComponent* Movement = CachedMovement.Get();
	if (!Movement || !GetOwner())
	{
		return EArenaMD3LegsState::Idle;
	}

	if (Movement->IsFalling())
	{
		return EArenaMD3LegsState::Jump;
	}

	const FVector Velocity2D = Movement->Velocity * FVector(1.0f, 1.0f, 0.0f);
	const float Speed = Velocity2D.Size();
	const bool bCrouching = Movement->IsCrouching();

	if (Speed < IdleSpeedThreshold)
	{
		return bCrouching ? EArenaMD3LegsState::IdleCrouch : EArenaMD3LegsState::Idle;
	}

	const FVector Forward = GetOwner()->GetActorForwardVector();
	const float Dot = FVector::DotProduct(Velocity2D.GetSafeNormal(), Forward);
	if (Dot < -BackwardDotThreshold)
	{
		return EArenaMD3LegsState::Back;
	}
	if (bCrouching)
	{
		return EArenaMD3LegsState::WalkCrouch;
	}
	return (Speed > RunSpeedThreshold) ? EArenaMD3LegsState::Run : EArenaMD3LegsState::Walk;
}

void UArenaMD3BodyComponent::ApplyMorphs(USkeletalMeshComponent* Comp, int32 FrameA, int32 FrameB, float Alpha)
{
	if (!Comp || !Comp->GetSkeletalMeshAsset())
	{
		return;
	}
	Comp->ClearMorphTargets();
	const TArray<TObjectPtr<UMorphTarget>>& Morphs = Comp->GetSkeletalMeshAsset()->GetMorphTargets();
	const bool bNamedFrames = Morphs.ContainsByPredicate([](const TObjectPtr<UMorphTarget>& Morph)
	{
		return Morph && Morph->GetName().StartsWith(TEXT("frame_"));
	});

	auto ApplyOne = [&Comp, &Morphs, bNamedFrames](int32 Frame, float Weight)
	{
		if (Frame <= 0 || Weight <= 0.0f)
		{
			return; // frame 0 IS the base mesh - no morph target needed to show it
		}
		if (bNamedFrames)
		{
			// Import can omit an all-zero target or reorder targets. The
			// absolute frame name keeps geometry synchronized with MD3 tags.
			// A missing target intentionally leaves the base pose unchanged.
			Comp->SetMorphTarget(FName(*FString::Printf(TEXT("frame_%04d"), Frame)), Weight);
			return;
		}
		// Compatibility with assets generated before named-frame exports.
		const int32 Index = Frame - 1;
		if (Morphs.IsValidIndex(Index) && Morphs[Index])
		{
			Comp->SetMorphTarget(Morphs[Index]->GetFName(), Weight);
		}
	};

	if (FrameA == FrameB)
	{
		ApplyOne(FrameA, 1.0f);
	}
	else
	{
		ApplyOne(FrameA, 1.0f - Alpha);
		ApplyOne(FrameB, Alpha);
	}
}

void UArenaMD3BodyComponent::ApplyTagTransform(USceneComponent* Child, const FArenaMD3TagTrack& Track, int32 FrameA, int32 FrameB, float Alpha, bool bApplyTagScale) const
{
	if (!Child || Track.Frames.Num() == 0)
	{
		return;
	}
	const FTransform& A = Track.Frames.IsValidIndex(FrameA) ? Track.Frames[FrameA] : Track.Frames[0];
	const FTransform& B = Track.Frames.IsValidIndex(FrameB) ? Track.Frames[FrameB] : A;

	FTransform Result = A;
	Result.Blend(A, B, Alpha);
	if (!bApplyTagScale)
	{
		Result.SetScale3D(FVector::OneVector);
	}
	Child->SetRelativeTransform(Result);
}

void UArenaMD3BodyComponent::PlayFootstep()
{
	if (!ModelData || ModelData->FootstepClass.IsNone())
	{
		return;
	}
	const FString FootstepClass = CapitalizeFirst(ModelData->FootstepClass);
	const int32 Variant = FMath::RandRange(1, 4);
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Sounds/Footsteps/S_Step_%s%d.S_Step_%s%d"),
		*FootstepClass, Variant, *FootstepClass, Variant);
	if (USoundBase* Sound = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad()))
	{
		ArenaAudio::PlayWorld(this, Sound, GetOwner()->GetActorLocation(), EArenaSoundRange::Footstep);
	}
}

void UArenaMD3BodyComponent::NotifyPain(float HealthFraction)
{
	if (!ModelData || bDead)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastPainSoundTime < PainSoundCooldownSeconds)
	{
		return;
	}
	LastPainSoundTime = Now;

	const TCHAR* Tier = HealthFraction > 0.75f ? TEXT("100")
		: HealthFraction > 0.5f ? TEXT("75")
		: HealthFraction > 0.25f ? TEXT("50")
		: TEXT("25");
	const FString Model = CapitalizeFirst(ModelData->ModelName);
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Sounds/Voices/%s/S_Voice_%s_pain%s_1.S_Voice_%s_pain%s_1"),
		*Model, *Model, Tier, *Model, Tier);
	if (USoundBase* Sound = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad()))
	{
		ArenaAudio::PlayWorld(this, Sound, GetOwner()->GetActorLocation());
	}
}

void UArenaMD3BodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!ModelData)
	{
		return;
	}

	if (!bDead)
	{
		const UArenaCharacterMovementComponent* Movement = CachedMovement.Get();
		const bool bIsFalling = Movement && Movement->IsFalling();
		if (bIsFalling)
		{
			LegsLandOverrideEndTime = -1.0f; // re-jumping cancels any pending land-hold
		}
		else if (bWasFalling)
		{
			// Just touched down: hold LEGS_LAND for its own duration before
			// DeriveLegsState() resumes driving the ground-movement pose -
			// otherwise the imported LEGS_LAND clip (present for every model)
			// never plays, going straight from jump pose to walk/idle.
			const FArenaMD3AnimDef& LandDef = ModelData->GetAnimDef(EArenaMD3Anim::LegsLand);
			LegsLandOverrideEndTime = GetWorld()->GetTimeSeconds() + (LandDef.Num / FMath::Max(LandDef.Fps, 1.0f));
		}
		bWasFalling = bIsFalling;

		if (LegsLandOverrideEndTime >= 0.0f && GetWorld()->GetTimeSeconds() >= LegsLandOverrideEndTime)
		{
			LegsLandOverrideEndTime = -1.0f;
		}
		LegsState = (LegsLandOverrideEndTime >= 0.0f) ? EArenaMD3LegsState::Land : DeriveLegsState();
		LegsSeq.SetAnim(LegsStateToAnim(LegsState));

		if (TorsoOverrideEndTime >= 0.0f && GetWorld()->GetTimeSeconds() >= TorsoOverrideEndTime)
		{
			TorsoOverrideEndTime = -1.0f;
		}
		if (TorsoOverrideEndTime < 0.0f)
		{
			TorsoSeq.SetAnim(EArenaMD3Anim::TorsoStand);
		}
	}

	LegsSeq.Tick(DeltaTime);
	TorsoSeq.Tick(DeltaTime);

	int32 LegsA, LegsB, TorsoA, TorsoB;
	float LegsAlpha, TorsoAlpha;
	const FArenaMD3AnimDef& LegsDef = ModelData->GetAnimDef(LegsSeq.Anim);
	const FArenaMD3AnimDef& TorsoDef = ModelData->GetAnimDef(TorsoSeq.Anim);
	LegsSeq.GetFrames(LegsDef, LegsA, LegsB, LegsAlpha);
	TorsoSeq.GetFrames(TorsoDef, TorsoA, TorsoB, TorsoAlpha);

	if (!bDead)
	{
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			const float Target = FMath::Clamp(FRotator::NormalizeAxis(Pawn->GetBaseAimRotation().Pitch), -80.0f, 80.0f);
			AimPitch = FMath::FInterpTo(AimPitch, Target, DeltaTime, 18.0f);
		}
	}
	if (auto* Rig = Cast<UArenaRigAnimInstance>(RigComp->GetAnimInstance()))
	{
		float GroundOffset=ModelData->RigGroundOffset;
		const auto* Character=Cast<ACharacter>(GetOwner());
		if (!bDead && Character && CachedMovement.IsValid() && CachedMovement->IsMovingOnGround()
			&& ModelData->RigFootHeights.IsValidIndex(LegsA) && ModelData->RigFootHeights.IsValidIndex(LegsB))
		{
			const float Sole=FMath::Lerp(ModelData->RigFootHeights[LegsA],ModelData->RigFootHeights[LegsB],LegsAlpha);
			// Native CMC lifts CharacterMesh0 during crouch, preserving the standing origin.
			const ACharacter* Defaults=Character->GetClass()->GetDefaultObject<ACharacter>();
			GroundOffset=-Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()-Sole;
		}
		RigComp->SetRelativeLocation(FVector(0,0,GroundOffset));
		Rig->LowerA=LegsA; Rig->LowerB=LegsB; Rig->LowerAlpha=LegsAlpha;
		Rig->UpperA=TorsoA; Rig->UpperB=TorsoB; Rig->UpperAlpha=TorsoAlpha;
		Rig->LowerState=int32(LegsSeq.Anim); Rig->UpperState=int32(TorsoSeq.Anim);
		Rig->AimPitch=bDead ? 0.f : AimPitch;
	}
	else
	{
		ApplyMorphs(LowerComp, LegsA, LegsB, LegsAlpha);
		ApplyMorphs(UpperComp, TorsoA, TorsoB, TorsoAlpha);
		ApplyTagTransform(UpperComp, ModelData->TagTorso, LegsA, LegsB, LegsAlpha);
		if (!bDead) UpperComp->SetRelativeRotation(FRotator(AimPitch,0,0).Quaternion()*UpperComp->GetRelativeRotation().Quaternion());
		ApplyTagTransform(HeadComp, ModelData->TagHead, TorsoA, TorsoB, TorsoAlpha);
		ApplyTagTransform(WeaponAttachComp, ModelData->TagWeapon, TorsoA, TorsoB, TorsoAlpha, false);
	}

	// Footsteps at the half-cycle boundary of WALK/RUN/BACK/WALKCR (Q3
	// approximation: two footfalls per full animation cycle).
	const bool bWalkingCycle = !bDead &&
		(LegsState == EArenaMD3LegsState::Walk || LegsState == EArenaMD3LegsState::Run ||
		 LegsState == EArenaMD3LegsState::Back || LegsState == EArenaMD3LegsState::WalkCrouch);
	if (bWalkingCycle && LastLegsFrameA >= 0 && LegsDef.Num > 0)
	{
		const int32 Half = FMath::Max(LegsDef.Num / 2, 1);
		const int32 Rel = LegsA - LegsDef.First;
		const int32 LastRel = LastLegsFrameA - LegsDef.First;
		const bool bCrossedHalf = (LastRel < Half && Rel >= Half);
		const bool bWrapped = (Rel < LastRel);
		if (bCrossedHalf || bWrapped)
		{
			PlayFootstep();
		}
	}
	LastLegsFrameA = LegsA;
}
