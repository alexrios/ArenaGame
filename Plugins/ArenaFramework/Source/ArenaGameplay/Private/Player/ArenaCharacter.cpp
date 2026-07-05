// ArenaFramework

#include "Player/ArenaCharacter.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Attributes/ArenaHealthSet.h"
#include "Modes/ArenaGameMode.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Attributes/ArenaCombatSet.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaPlayerController.h"
#include "Player/ArenaPlayerState.h"
#include "Sound/SoundBase.h"
#include "Weapons/ArenaGA_Fire.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponDefaults.h"

AArenaCharacter::AArenaCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UArenaCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;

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

	WeaponComponent = CreateDefaultSubobject<UArenaWeaponComponent>(TEXT("WeaponComponent"));
	// Q3 spawn loadout: Gauntlet + Machinegun; everything else comes from pickups.
	WeaponComponent->DefaultWeapons = {
		UArenaWD_Gauntlet::StaticClass(),
		UArenaWD_Machinegun::StaticClass()
	};
}

void AArenaCharacter::PlayFireEffects()
{
	const UArenaWeaponDefinition* Weapon = WeaponComponent->GetCurrentWeapon();
	if (Weapon && !Weapon->FireSound.IsNull() && IsLocallyControlled())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Weapon->FireSound.LoadSynchronous(), GetActorLocation());
	}
	if (HasAuthority())
	{
		MulticastFireFX();
	}
}

void AArenaCharacter::MulticastFireFX_Implementation()
{
	if (IsLocallyControlled())
	{
		return; // owner already played the predicted sound
	}
	const UArenaWeaponDefinition* Weapon = WeaponComponent->GetCurrentWeapon();
	if (Weapon && !Weapon->FireSound.IsNull())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Weapon->FireSound.LoadSynchronous(), GetActorLocation());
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
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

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
			Subsystem->AddMappingContext(DefaultInputContext, 0);
		}
	}

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AArenaCharacter::Input_Move);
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

	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Arena_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;

	LookAction = NewObject<UInputAction>(this, TEXT("IA_Arena_Look"));
	LookAction->ValueType = EInputActionValueType::Axis2D;

	JumpAction = NewObject<UInputAction>(this, TEXT("IA_Arena_Jump"));
	JumpAction->ValueType = EInputActionValueType::Boolean;

	CrouchAction = NewObject<UInputAction>(this, TEXT("IA_Arena_Crouch"));
	CrouchAction->ValueType = EInputActionValueType::Boolean;

	DefaultInputContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Arena_Default"));

	// Move: X = right, Y = forward (UE template convention).
	{
		// W -> +Y
		FEnhancedActionKeyMapping& W = DefaultInputContext->MapKey(MoveAction, EKeys::W);
		UInputModifierSwizzleAxis* SwizzleW = NewObject<UInputModifierSwizzleAxis>(this);
		SwizzleW->Order = EInputAxisSwizzle::YXZ;
		W.Modifiers.Add(SwizzleW);

		// S -> -Y
		FEnhancedActionKeyMapping& S = DefaultInputContext->MapKey(MoveAction, EKeys::S);
		UInputModifierSwizzleAxis* SwizzleS = NewObject<UInputModifierSwizzleAxis>(this);
		SwizzleS->Order = EInputAxisSwizzle::YXZ;
		S.Modifiers.Add(SwizzleS);
		S.Modifiers.Add(NewObject<UInputModifierNegate>(this));

		// D -> +X
		DefaultInputContext->MapKey(MoveAction, EKeys::D);

		// A -> -X
		FEnhancedActionKeyMapping& A = DefaultInputContext->MapKey(MoveAction, EKeys::A);
		A.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}

	// Look: mouse XY; negate Y so mouse-up looks up.
	{
		FEnhancedActionKeyMapping& Mouse = DefaultInputContext->MapKey(LookAction, EKeys::Mouse2D);
		UInputModifierNegate* NegateY = NewObject<UInputModifierNegate>(this);
		NegateY->bX = false;
		NegateY->bY = true;
		NegateY->bZ = false;
		Mouse.Modifiers.Add(NegateY);
	}

	DefaultInputContext->MapKey(JumpAction, EKeys::SpaceBar);
	DefaultInputContext->MapKey(CrouchAction, EKeys::LeftControl);
	DefaultInputContext->MapKey(CrouchAction, EKeys::C);

	FireAction = NewObject<UInputAction>(this, TEXT("IA_Arena_Fire"));
	FireAction->ValueType = EInputActionValueType::Boolean;
	DefaultInputContext->MapKey(FireAction, EKeys::LeftMouseButton);

	NextWeaponAction = NewObject<UInputAction>(this, TEXT("IA_Arena_NextWeapon"));
	NextWeaponAction->ValueType = EInputActionValueType::Boolean;
	DefaultInputContext->MapKey(NextWeaponAction, EKeys::MouseScrollUp);
	DefaultInputContext->MapKey(NextWeaponAction, EKeys::E);

	PrevWeaponAction = NewObject<UInputAction>(this, TEXT("IA_Arena_PrevWeapon"));
	PrevWeaponAction->ValueType = EInputActionValueType::Boolean;
	DefaultInputContext->MapKey(PrevWeaponAction, EKeys::MouseScrollDown);
	DefaultInputContext->MapKey(PrevWeaponAction, EKeys::Q);

	ScoreboardAction = NewObject<UInputAction>(this, TEXT("IA_Arena_Scoreboard"));
	ScoreboardAction->ValueType = EInputActionValueType::Boolean;
	DefaultInputContext->MapKey(ScoreboardAction, EKeys::Tab);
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
		// Triggered fires every held frame; the ability's refire gate does the pacing.
		ASC->TryActivateAbilityByClass(UArenaGA_Fire::StaticClass());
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

void AArenaCharacter::Input_Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator YawRotation(0.0f, GetControlRotation().Yaw, 0.0f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void AArenaCharacter::Input_Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AArenaCharacter::Input_CrouchStart(const FInputActionValue& Value)
{
	Crouch();
}

void AArenaCharacter::Input_CrouchStop(const FInputActionValue& Value)
{
	UnCrouch();
}
