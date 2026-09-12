// ArenaFramework

#include "Player/ArenaCharacter.h"
#include "ArenaGameplayTags.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Player/ArenaRewindComponent.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Input/ArenaDefaultInputLayout.h"
#include "Settings/ArenaGameUserSettings.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "Attributes/ArenaHealthSet.h"
#include "Modes/ArenaGameMode.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Attributes/ArenaCombatSet.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Data/ArenaPlayerModelData.h"
#include "Kismet/GameplayStatics.h"
#include "Audio/ArenaAudio.h"
#include "Net/UnrealNetwork.h"
#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaMD3BodyComponent.h"
#include "Player/ArenaPlayerController.h"
#include "Player/ArenaPlayerState.h"
#include "Sound/SoundBase.h"
#include "Weapons/ArenaGA_Fire.h"
#include "Weapons/ArenaViewModelComponent.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponDefaults.h"

AArenaCharacter::AArenaCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UArenaCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // enabled only while an MD3 corpse falls

	// Q3 player box 30x30x56 qu at 1 qu = 3.125 uu -> ~94 wide, 175 tall.
	// Capsule R42 inscribes the box width; widen toward 46 if doorways snag (M1).
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 88.0f);

	// Q3 eye height: 26 qu above origin -> 156 uu above floor -> 68 above capsule center.
	BaseEyeHeight = 68.0f;
	CrouchedEyeHeight = 50.0f;

	// FPS: pawn yaw follows the controller.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, BaseEyeHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;
	// Compress only view-model depth, keeping the same on-screen projection.
	FirstPersonCamera->SetEnableFirstPersonScale(true);
	FirstPersonCamera->SetFirstPersonScale(0.1f);
	FirstPersonCamera->SetEnableFirstPersonFieldOfView(true);
	FirstPersonCamera->SetFirstPersonFieldOfView(90.0f);

	FirstPersonWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonWeaponMesh"));
	FirstPersonWeaponMesh->SetupAttachment(FirstPersonCamera);
	FirstPersonWeaponMesh->SetRelativeLocation(FirstPersonWeaponOffset);
	FirstPersonWeaponMesh->SetOnlyOwnerSee(true);
	FirstPersonWeaponMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	FirstPersonWeaponMesh->SetCastShadow(false);
	FirstPersonWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ThirdPersonWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonWeaponMesh"));
	// RefreshCharacterModel attaches the loaded weapon to its actual rig/tag.
	ThirdPersonWeaponMesh->SetupAttachment(GetMesh());
	ThirdPersonWeaponMesh->SetRelativeLocationAndRotation(ThirdPersonWeaponOffset, ThirdPersonWeaponRotation);
	ThirdPersonWeaponMesh->SetOwnerNoSee(true);
	ThirdPersonWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Muzzle flash / spinning barrel: attached at the weapon mesh's own
	// tag_flash/tag_barrel sockets (baked in by ImportOAAssets.py), so no
	// manual transform is needed here - hidden until a mesh with that socket
	// is assigned (RefreshWeaponMeshes) and UArenaViewModelComponent drives them.
	FirstPersonFlashMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonFlashMesh"));
	FirstPersonFlashMesh->SetupAttachment(FirstPersonWeaponMesh, TEXT("tag_flash"));
	FirstPersonFlashMesh->SetOnlyOwnerSee(true);
	FirstPersonFlashMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	FirstPersonFlashMesh->SetCastShadow(false);
	FirstPersonFlashMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonFlashMesh->SetVisibility(false);

	FirstPersonBarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonBarrelMesh"));
	FirstPersonBarrelMesh->SetupAttachment(FirstPersonWeaponMesh, TEXT("tag_barrel"));
	FirstPersonBarrelMesh->SetOnlyOwnerSee(true);
	FirstPersonBarrelMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	FirstPersonBarrelMesh->SetCastShadow(false);
	FirstPersonBarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ThirdPersonFlashMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonFlashMesh"));
	ThirdPersonFlashMesh->SetupAttachment(ThirdPersonWeaponMesh, TEXT("tag_flash"));
	ThirdPersonFlashMesh->SetOwnerNoSee(true);
	ThirdPersonFlashMesh->SetCastShadow(false);
	ThirdPersonFlashMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThirdPersonFlashMesh->SetVisibility(false);

	ThirdPersonBarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonBarrelMesh"));
	ThirdPersonBarrelMesh->SetupAttachment(ThirdPersonWeaponMesh, TEXT("tag_barrel"));
	ThirdPersonBarrelMesh->SetOwnerNoSee(true);
	ThirdPersonBarrelMesh->SetCastShadow(false);
	ThirdPersonBarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ViewModelComponent = CreateDefaultSubobject<UArenaViewModelComponent>(TEXT("ViewModelComponent"));

	RewindComponent = CreateDefaultSubobject<UArenaRewindComponent>(TEXT("RewindHistory"));
	WeaponComponent = CreateDefaultSubobject<UArenaWeaponComponent>(TEXT("WeaponComponent"));
	// Q3 spawn loadout: Gauntlet + Machinegun; everything else comes from pickups.
	WeaponComponent->DefaultWeapons = {
		UArenaWD_Gauntlet::StaticClass(),
		UArenaWD_Machinegun::StaticClass()
	};

	// Inert until RefreshCharacterModel() loads a PMD_* asset (PossessedBy /
	// OnCharacterInfoChanged) - the legacy Manny mesh (GetMesh()) stays as
	// constructed until then.
	MD3BodyComponent = CreateDefaultSubobject<UArenaMD3BodyComponent>(TEXT("MD3BodyComponent"));
	MD3BodyComponent->SetupAttachment(GetMesh());
}

void AArenaCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	// First-person primitives are compressed to one tenth of their world depth.
	// Keep their rear faces in front of the near plane, including at wide FOVs.
	OutResult.PerspectiveNearClipPlane = 0.5f;
}

void AArenaCharacter::BeginPlay()
{
	Super::BeginPlay();
	WeaponComponent->OnCurrentWeaponChanged.AddUObject(this, &AArenaCharacter::RefreshWeaponMeshes);
	RefreshWeaponMeshes();
}

void AArenaCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !bDead || bGibbed) return;

	// Keep corpse motion separate from the living character controller. Queries
	// hit the arena and movers, while the dead pawn never blocks players or shots.
	// Use blocking responses to the pawn channel, so pickup/flag overlap
	// volumes cannot become invisible shelves underneath a falling corpse.
	FCollisionResponseParams Responses;
	Responses.CollisionResponse.SetAllChannels(ECR_Ignore);
	Responses.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
	Responses.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaCorpseFall), false, this);
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	float Remaining = FMath::Min(DeltaSeconds, 0.1f);
	while (Remaining > SMALL_NUMBER)
	{
		const float Step = FMath::Min(Remaining, 1.0f / 60.0f);
		Remaining -= Step;
		CorpseVelocity.Z += GetCharacterMovement()->GetGravityZ() * Step;
		const FVector Start = GetActorLocation();
		const FVector Delta = CorpseVelocity * Step;
		FHitResult Hit;
		if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Delta, FQuat::Identity, ECC_Pawn, Shape, Query, Responses))
		{
			SetActorLocation(Start + Delta * Hit.Time);
			if (Hit.ImpactNormal.Z >= 0.5f)
			{
				const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector, Hit.ImpactNormal);
				SetActorLocation(Hit.ImpactPoint + Hit.ImpactNormal * HalfHeight);
				SetActorRotation(Slope * FRotator(0.0f, GetActorRotation().Yaw, 0.0f).Quaternion());
				CorpseVelocity = FVector::ZeroVector;
				SetActorTickEnabled(false);
				ForceNetUpdate();
				break;
			}
			CorpseVelocity = FVector::VectorPlaneProject(CorpseVelocity, Hit.ImpactNormal);
		}
		else SetActorLocation(Start + Delta);
	}
}

void AArenaCharacter::RefreshWeaponMeshes()
{
	if (LightningBeam.IsValid()) LightningBeam->Destroy();
	LightningBeam.Reset();
	const UArenaWeaponDefinition* Weapon = WeaponComponent->GetCurrentWeapon();
	UStaticMesh* WorldMesh = (Weapon && !Weapon->WorldMesh.IsNull())
		? Weapon->WorldMesh.LoadSynchronous() : nullptr;
	// ViewMesh is a rarely-needed override; every current OA weapon only has
	// one model, so this transparently falls back to WorldMesh for both FP/TP.
	UStaticMesh* HandMesh = (Weapon && !Weapon->ViewMesh.IsNull())
		? Weapon->ViewMesh.LoadSynchronous() : WorldMesh;
	UStaticMesh* FlashMesh = (Weapon && !Weapon->MuzzleFlashMesh.IsNull())
		? Weapon->MuzzleFlashMesh.LoadSynchronous() : nullptr;
	UStaticMesh* BarrelMesh = (Weapon && !Weapon->BarrelMesh.IsNull())
		? Weapon->BarrelMesh.LoadSynchronous() : nullptr;

	const bool bChanged = FirstPersonWeaponMesh->GetStaticMesh() != HandMesh;
	FirstPersonWeaponMesh->SetStaticMesh(HandMesh);
	ThirdPersonWeaponMesh->SetStaticMesh(WorldMesh);
	FirstPersonFlashMesh->SetStaticMesh(FlashMesh);
	FirstPersonBarrelMesh->SetStaticMesh(BarrelMesh);
	ThirdPersonFlashMesh->SetStaticMesh(FlashMesh);
	ThirdPersonBarrelMesh->SetStaticMesh(BarrelMesh);
	FirstPersonFlashMesh->SetVisibility(false);
	ThirdPersonFlashMesh->SetVisibility(false);

	// Editor-tuned offsets land after the constructor snapshot; re-apply.
	const FVector ViewModelOffsetAdjust = Weapon ? Weapon->ViewModelOffsetAdjust : FVector::ZeroVector;
	const FVector FirstPersonBasePose = FirstPersonWeaponOffset + ViewModelOffsetAdjust;
	FirstPersonWeaponMesh->SetRelativeLocation(FirstPersonBasePose);
	FirstPersonWeaponMesh->SetRelativeScale3D(FVector(FirstPersonWeaponScale));
	ThirdPersonWeaponMesh->SetRelativeScale3D(FVector::OneVector);
	if (MD3BodyComponent->HasValidModel())
	{
		// Attached to the MD3 body's tag_weapon attach point (RefreshCharacterModel)
		// - the tag transform already IS the weapon pose, unlike the Manny
		// hand_r socket which needed a hand-tuned offset.
		ThirdPersonWeaponMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	else
	{
		ThirdPersonWeaponMesh->SetRelativeLocationAndRotation(ThirdPersonWeaponOffset, ThirdPersonWeaponRotation);
	}

	ViewModelComponent->SetTargets(FirstPersonWeaponMesh, FirstPersonBasePose, FRotator::ZeroRotator,
		FirstPersonFlashMesh, FirstPersonBarrelMesh, ThirdPersonFlashMesh, ThirdPersonBarrelMesh);

	// Q3 weapon-change blip + raise/drop pose, local player only for the sound
	// (view-model motion is local-only anyway - other players don't see it).
	if (bWeaponMeshInitialized && bChanged)
	{
		if (Weapon)
		{
			ViewModelComponent->NotifyWeaponSwitch(Weapon->PutDownTime, Weapon->RaiseTime);
		}
		if (IsLocallyControlled() && !bDead)
		{
			static const FSoftObjectPath ChangeSoundPath(
				TEXT("/Game/Arena/OA/Sounds/Weapons/S_WeaponChange.S_WeaponChange"));
			if (USoundBase* ChangeSound = Cast<USoundBase>(ChangeSoundPath.TryLoad()))
			{
				UGameplayStatics::PlaySound2D(this, ChangeSound);
			}
		}
	}
	bWeaponMeshInitialized = true;
}

void AArenaCharacter::PlayFireEffects()
{
	const UArenaWeaponDefinition* Weapon = WeaponComponent->GetCurrentWeapon();
	if (Weapon && !Weapon->FireSound.IsNull() && IsLocallyControlled())
	{
		ArenaAudio::PlayWorld(this, Weapon->FireSound.LoadSynchronous(), GetActorLocation(), EArenaSoundRange::Weapon);
	}
	if (MD3BodyComponent->HasValidModel())
	{
		MD3BodyComponent->NotifyAttack(Weapon && Weapon->WeaponSlot == 1); // slot 1 = Gauntlet melee
	}
	ViewModelComponent->NotifyFire();
	if (HasAuthority())
	{
		MulticastFireFX();
	}
}

void AArenaCharacter::MulticastFireFX_Implementation()
{
	if (IsLocallyControlled())
	{
		return; // owner already played the predicted anim/kick/flash/sound - this
		        // multicast is only for everyone else's view of this character
	}
	const UArenaWeaponDefinition* Weapon = WeaponComponent->GetCurrentWeapon();
	if (MD3BodyComponent->HasValidModel())
	{
		MD3BodyComponent->NotifyAttack(Weapon && Weapon->WeaponSlot == 1); // slot 1 = Gauntlet melee
	}
	ViewModelComponent->NotifyFire();
	if (Weapon && !Weapon->FireSound.IsNull())
	{
		ArenaAudio::PlayWorld(this, Weapon->FireSound.LoadSynchronous(), GetActorLocation(), EArenaSoundRange::Weapon);
	}
}

FVector AArenaCharacter::GetWeaponMuzzleLocation() const
{
	const UStaticMeshComponent* WeaponMesh = IsLocallyControlled() && !bDead ? FirstPersonWeaponMesh.Get() : ThirdPersonWeaponMesh.Get();
	if (WeaponMesh && WeaponMesh->GetStaticMesh())
	{
		return WeaponMesh->DoesSocketExist(TEXT("tag_flash")) ? WeaponMesh->GetSocketLocation(TEXT("tag_flash"))
			: WeaponMesh->GetComponentLocation() + WeaponMesh->GetForwardVector() * 40.0f;
	}
	return GetPawnViewLocation() + GetBaseAimRotation().Vector() * 44.0f;
}

void AArenaCharacter::MulticastHitscanFX_Implementation(int32 WeaponSlot, const TArray<FArenaShotVisual>& Shots)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	for (int32 i = 0; i < Shots.Num(); ++i)
	{
		const FArenaShotVisual& Shot = Shots[i];
		if (WeaponSlot == 6)
		{
			if (LightningBeam.IsValid()) LightningBeam->RefreshBeam(Shot.End);
			else LightningBeam = AArenaCombatEffect::SpawnBeam(this, Shot.End, WeaponSlot);
		}
		else if (WeaponSlot != 1 && i < 4)
		{
			AArenaCombatEffect::SpawnBeam(this, Shot.End, WeaponSlot);
		}
		if (Shot.bHit)
		{
			AArenaCombatEffect::SpawnBurst(this, FVector(Shot.End) + FVector(Shot.Normal) * 3.0f,
				AArenaCombatEffect::WeaponColor(WeaponSlot), WeaponSlot == 7 ? 18.0f : 7.0f, 0.16f);
		}
	}
}

UAbilitySystemComponent* AArenaCharacter::GetAbilitySystemComponent() const
{
	const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>();
	return ArenaPS ? ArenaPS->GetArenaAbilitySystemComponent() : nullptr;
}

UArenaCharacterMovementComponent* AArenaCharacter::GetArenaMovementComponent() const
{
	return Cast<UArenaCharacterMovementComponent>(GetCharacterMovement());
}

void AArenaCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArenaCharacter, bDead);
	DOREPLIFETIME(AArenaCharacter, bGibbed);
	DOREPLIFETIME(AArenaCharacter, DeathVariant);
}

void AArenaCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilityActorInfo();

	// Server: fresh life - reset spawn attributes and watch for death.
	if (AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		ArenaPS->ResetSpawnAttributes();
		ArenaPS->GetHealthSet()->OnOutOfHealth.AddUObject(this, &AArenaCharacter::HandleOutOfHealth);
		ArenaPS->GetHealthSet()->OnDamageTaken.AddUObject(this, &AArenaCharacter::HandleDamageTaken);

		// Grant the fire ability once per ASC (it survives respawns on the PlayerState).
		UArenaAbilitySystemComponent* ASC = ArenaPS->GetArenaAbilitySystemComponent();
		if (!ASC->FindAbilitySpecFromClass(UArenaGA_Fire::StaticClass()))
		{
			ASC->GiveAbility(FGameplayAbilitySpec(UArenaGA_Fire::StaticClass(), 1, INDEX_NONE, this));
		}

		if (!ArenaPS->OnCharacterInfoChanged.IsBoundToObject(this))
		{
			ArenaPS->OnCharacterInfoChanged.AddUObject(this, &AArenaCharacter::RefreshCharacterModel);
		}
		RefreshCharacterModel();
	}
}

void AArenaCharacter::HandleOutOfHealth(AActor* EffectInstigator, AActor* EffectCauser, const FGameplayEffectSpec& Spec)
{
	if (bDead || !HasAuthority())
	{
		return;
	}

	// This pawn's life is over; stop listening (a fresh pawn re-binds on respawn).
	if (const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		bGibbed = ArenaPS->GetHealthSet()->WasLastDeathGib();
		ArenaPS->GetHealthSet()->OnOutOfHealth.RemoveAll(this);
		ArenaPS->GetHealthSet()->OnDamageTaken.RemoveAll(this);
		if (SpeedMultiplierHandle.IsValid())
		{
			ArenaPS->GetArenaAbilitySystemComponent()->GetGameplayAttributeValueChangeDelegate(
				UArenaCombatSet::GetSpeedMultiplierAttribute()).Remove(SpeedMultiplierHandle);
		}
	}

	DeathVariant = static_cast<uint8>(FMath::RandRange(0, 2));
	bDead = true;
	PlayDeathEffects(); // listen server plays locally; clients via OnRep_Dead

	if (AArenaGameMode* GameMode = GetWorld()->GetAuthGameMode<AArenaGameMode>())
	{
		GameMode->PlayerKilled(GetController(), EffectInstigator, Spec.GetDynamicAssetTags());
	}

	DetachFromControllerPendingDestroy();
	SetLifeSpan(10.0f); // corpse despawn
}

void AArenaCharacter::HandleDamageTaken(AActor* EffectInstigator, float Damage)
{
	// Notify the ATTACKER's client (Q3 EV_HIT hit-confirm). Instigator is the
	// attacker's PlayerState; its owner is the controller.
	if (const APlayerState* AttackerPS = Cast<APlayerState>(EffectInstigator);
		AttackerPS && AttackerPS != GetPlayerState<APlayerState>())
	{
		if (AArenaPlayerController* AttackerPC = Cast<AArenaPlayerController>(AttackerPS->GetOwner()))
		{
			AttackerPC->ClientHitConfirm();
		}
	}

	// Pain vocal, tiered by health remaining - suppressed once bDead (the
	// killing blow's OnDamageTaken can fire before OnOutOfHealth flips it,
	// but MD3BodyComponent::NotifyPain has its own bDead guard too).
	if (!bDead)
	{
		if (const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
		{
			const UArenaHealthSet* HealthSet = ArenaPS->GetHealthSet();
			const float MaxHealth = HealthSet->GetMaxHealth();
			const float Fraction = MaxHealth > 0.0f ? HealthSet->GetHealth() / MaxHealth : 1.0f;
			MulticastNotifyPain(Fraction);
		}
	}
}

void AArenaCharacter::MulticastNotifyPain_Implementation(float HealthFraction)
{
	MD3BodyComponent->NotifyPain(HealthFraction);
}

void AArenaCharacter::OnRep_Dead()
{
	if (bDead)
	{
		PlayDeathEffects();
	}
}

void AArenaCharacter::PlayDeathEffects()
{
	CorpseVelocity = GetVelocity();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	// View model goes away; the hand weapon stays on the corpse for everyone.
	FirstPersonWeaponMesh->SetHiddenInGame(true, true);
	ThirdPersonWeaponMesh->SetOwnerNoSee(false);

	if (MD3BodyComponent->HasValidModel())
	{
		// Q3 death anims (BOTH_DEATH1-3 + DEAD hold) replace ragdoll for MD3 pawns.
		MD3BodyComponent->SetFirstPersonHidden(false); // Q3 death cam: you see your own corpse
		MD3BodyComponent->NotifyDeath(DeathVariant, bGibbed);
		SetActorTickEnabled(HasAuthority() && !bGibbed);
		return;
	}

	// Manny/skeletal path (no MD3 model resolved): ragdoll, unchanged.
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetOwnerNoSee(false); // you get to see your own corpse (Q3 death cam vibe)
	Body->SetCollisionProfileName(TEXT("Ragdoll"));
	Body->SetSimulatePhysics(true);

	// Gib placeholder until a real cue/mesh-swap: hurl the ragdoll skyward.
	// Cosmetic only, so per-machine randomness is fine.
	if (bGibbed)
	{
		const FVector Burst(FMath::FRandRange(-600.0f, 600.0f),
			FMath::FRandRange(-600.0f, 600.0f), FMath::FRandRange(1200.0f, 1800.0f));
		Body->SetAllPhysicsLinearVelocity(Burst);
	}
}

void AArenaCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitAbilityActorInfo();

	if (AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		if (!ArenaPS->OnCharacterInfoChanged.IsBoundToObject(this))
		{
			ArenaPS->OnCharacterInfoChanged.AddUObject(this, &AArenaCharacter::RefreshCharacterModel);
		}
		RefreshCharacterModel();
	}
}

void AArenaCharacter::RefreshCharacterModel()
{
	// PlayerState can change models during the corpse lifetime; keep its death pose.
	if (bDead) return;
	const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>();
	if (!ArenaPS || !MD3BodyComponent)
	{
		return;
	}

	UArenaPlayerModelData* ModelData = UArenaPlayerModelData::LoadForModel(ArenaPS->CharacterModel);
	if (!ModelData)
	{
		// Model not (yet) batch-imported - fall back to the always-available default.
		ModelData = UArenaPlayerModelData::LoadForModel(TEXT("sarge"));
	}
	if (!ModelData)
	{
		return; // OA character pipeline hasn't been run at all - keep the legacy Manny mesh
	}

	// CMC smooths CharacterMesh0 for simulated proxies. The cosmetic body must
	// inherit that transform so packet arrivals do not visibly snap the player.
	const FTransform MeshBase = GetClass()->GetDefaultObject<ACharacter>()->GetMesh()->GetRelativeTransform();
	MD3BodyComponent->SetRelativeTransform(MeshBase.Inverse());
	MD3BodyComponent->SetModel(ModelData);
	MD3BodyComponent->SetTeamId(ArenaPS->TeamId);
	MD3BodyComponent->SetFirstPersonHidden(true);

	// The legacy Manny mesh is superseded once a real MD3 model is active.
	GetMesh()->SetVisibility(false);

	// tag_weapon now lives on the MD3 body, not the Manny skeleton's hand_r socket.
	ThirdPersonWeaponMesh->AttachToComponent(MD3BodyComponent->GetWeaponAttach(),
		FAttachmentTransformRules::SnapToTargetIncludingScale);
	ThirdPersonWeaponMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
}

void AArenaCharacter::InitAbilityActorInfo()
{
	if (AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		UArenaAbilitySystemComponent* ASC = ArenaPS->GetArenaAbilitySystemComponent();
		ASC->InitAbilityActorInfo(ArenaPS, this);

		if (!SpeedMultiplierHandle.IsValid())
		{
			SpeedMultiplierHandle = ASC->GetGameplayAttributeValueChangeDelegate(
				UArenaCombatSet::GetSpeedMultiplierAttribute())
				.AddUObject(this, &AArenaCharacter::OnSpeedMultiplierChanged);
		}
		if (UArenaCharacterMovementComponent* MoveComp = GetArenaMovementComponent())
		{
			MoveComp->ArenaSpeedMultiplier =
				ASC->GetNumericAttribute(UArenaCombatSet::GetSpeedMultiplierAttribute());
		}
	}
}

void AArenaCharacter::OnSpeedMultiplierChanged(const FOnAttributeChangeData& Data)
{
	if (UArenaCharacterMovementComponent* MoveComp = GetArenaMovementComponent())
	{
		MoveComp->ArenaSpeedMultiplier = Data.NewValue;
	}
}

void AArenaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	BuildDefaultInput();

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->ClearAllMappings();
			// Register with user settings first so saved rebinds override the
			// defaults when the mappings are built.
			if (UEnhancedInputUserSettings* UserSettings = Subsystem->GetUserSettings())
			{
				UserSettings->RegisterInputMappingContext(DefaultInputContext);
			}
			Subsystem->AddMappingContext(DefaultInputContext, 0);
		}
	}

	ApplyUserSettings();

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveForwardAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_MoveForward);
	Input->BindAction(MoveBackwardAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_MoveBackward);
	Input->BindAction(MoveRightAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_MoveRight);
	Input->BindAction(MoveLeftAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_MoveLeft);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &AArenaCharacter::Input_CrouchStart);
	Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AArenaCharacter::Input_CrouchStop);
	Input->BindAction(FireAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_Fire);
	Input->BindAction(NextWeaponAction, ETriggerEvent::Started, this, &AArenaCharacter::Input_NextWeapon);
	Input->BindAction(PrevWeaponAction, ETriggerEvent::Started, this, &AArenaCharacter::Input_PrevWeapon);
	Input->BindAction(ScoreboardAction, ETriggerEvent::Started, this, &AArenaCharacter::Input_ScoreboardShow);
	Input->BindAction(ScoreboardAction, ETriggerEvent::Completed, this, &AArenaCharacter::Input_ScoreboardHide);
}

void AArenaCharacter::BuildDefaultInput()
{
	if (DefaultInputContext)
	{
		return;
	}

	const FArenaDefaultInputLayout Layout = FArenaDefaultInputLayout::Build(this);
	DefaultInputContext = Layout.Context;
	MoveForwardAction = Layout.MoveForward;
	MoveBackwardAction = Layout.MoveBackward;
	MoveRightAction = Layout.MoveRight;
	MoveLeftAction = Layout.MoveLeft;
	LookAction = Layout.Look;
	JumpAction = Layout.Jump;
	CrouchAction = Layout.Crouch;
	FireAction = Layout.Fire;
	NextWeaponAction = Layout.NextWeapon;
	PrevWeaponAction = Layout.PrevWeapon;
	ScoreboardAction = Layout.Scoreboard;
}

void AArenaCharacter::ApplyUserSettings()
{
	if (const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		FirstPersonCamera->SetFieldOfView(Settings->FieldOfView);
	}
}

void AArenaCharacter::Input_ScoreboardShow(const FInputActionValue& Value)
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AArenaDebugHUD* HUD = PC->GetHUD<AArenaDebugHUD>())
		{
			HUD->bShowScoreboard = true;
		}
	}
}

void AArenaCharacter::Input_ScoreboardHide(const FInputActionValue& Value)
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AArenaDebugHUD* HUD = PC->GetHUD<AArenaDebugHUD>())
		{
			HUD->bShowScoreboard = false;
		}
	}
}

void AArenaCharacter::Input_Fire(const FInputActionValue& Value)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		// Bind the view direction to this activation; movement packets may arrive later.
		if (!WeaponComponent->CanFire()) return;
		auto* Aim = new FGameplayAbilityTargetData_LocationInfo();
		Aim->SourceLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		Aim->SourceLocation.LiteralTransform = FTransform(GetBaseAimRotation());
		FGameplayEventData Event;
		Event.EventTag = ArenaGameplayTags::Ability_Weapon_Fire;
		Event.Instigator = this;
		Event.TargetData.Add(Aim);
		ASC->HandleGameplayEvent(Event.EventTag, &Event);
	}
}

void AArenaCharacter::Input_NextWeapon(const FInputActionValue& Value)
{
	WeaponComponent->SelectNextWeapon();
}

void AArenaCharacter::Input_PrevWeapon(const FInputActionValue& Value)
{
	WeaponComponent->SelectPrevWeapon();
}

void AArenaCharacter::Input_MoveForward(const FInputActionValue& Value)
{
	ApplyMoveInput(FVector2D(0.0f, Value.Get<float>()));
}

void AArenaCharacter::Input_MoveBackward(const FInputActionValue& Value)
{
	ApplyMoveInput(FVector2D(0.0f, -Value.Get<float>()));
}

void AArenaCharacter::Input_MoveRight(const FInputActionValue& Value)
{
	ApplyMoveInput(FVector2D(Value.Get<float>(), 0.0f));
}

void AArenaCharacter::Input_MoveLeft(const FInputActionValue& Value)
{
	ApplyMoveInput(FVector2D(-Value.Get<float>(), 0.0f));
}

void AArenaCharacter::ApplyMoveInput(const FVector2D& Axis)
{
	const FRotator YawRotation(0.0f, GetControlRotation().Yaw, 0.0f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void AArenaCharacter::Input_Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const float Sensitivity = Settings ? Settings->MouseSensitivity : 1.0f;
	AddControllerYawInput(Axis.X * Sensitivity);
	AddControllerPitchInput(Axis.Y * Sensitivity);
}

void AArenaCharacter::Input_CrouchStart(const FInputActionValue& Value)
{
	Crouch();
}

void AArenaCharacter::Input_CrouchStop(const FInputActionValue& Value)
{
	UnCrouch();
}

void AArenaCharacter::Jump()
{
    Super::Jump();
    if (IsLocallyControlled())
        if (const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
            GetArenaMovementComponent()->JumpInputBufferRemaining = Settings->JumpBufferMilliseconds * 0.001f;
}
void AArenaCharacter::ClearJumpInput(float Dt)
{
    UArenaCharacterMovementComponent* Movement = GetArenaMovementComponent();
    const bool bRetainPress = !bDead && !bWasJumping && Movement->JumpInputBufferRemaining > Dt;
    Super::ClearJumpInput(Dt);
    Movement->JumpInputBufferRemaining = bWasJumping ? 0.0f : FMath::Max(0.0f, Movement->JumpInputBufferRemaining - Dt);
    if (bRetainPress) bPressedJump = true;
}
