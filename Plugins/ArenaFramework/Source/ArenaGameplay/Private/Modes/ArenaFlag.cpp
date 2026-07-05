// ArenaFramework

#include "Modes/ArenaFlag.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modes/ArenaCTFGameMode.h"
#include "Net/UnrealNetwork.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"
#include "TimerManager.h"

AArenaFlag::AArenaFlag()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	TouchVolume = CreateDefaultSubobject<USphereComponent>(TEXT("TouchVolume"));
	SetRootComponent(TouchVolume);
	TouchVolume->InitSphereRadius(80.0f);
	TouchVolume->SetCollisionProfileName(TEXT("Trigger"));

	FlagMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlagMesh"));
	FlagMesh->SetupAttachment(TouchVolume);
	FlagMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlagMesh->SetRelativeScale3D(FVector(0.4f, 0.4f, 1.6f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMeshFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (ConeMeshFinder.Succeeded())
	{
		FlagMesh->SetStaticMesh(ConeMeshFinder.Object);
	}
}

void AArenaFlag::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArenaFlag, FlagState);
}

void AArenaFlag::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();

	// OpenArena flag model per team (all machines; TeamId comes from map data).
	// Falls back to the tinted cone from the constructor if the OA pass isn't imported.
	const FSoftObjectPath FlagMeshPath(TeamId == 0
		? TEXT("/Game/Arena/OA/Flags/SM_F_RedFlag.SM_F_RedFlag")
		: TEXT("/Game/Arena/OA/Flags/SM_F_BlueFlag.SM_F_BlueFlag"));
	if (UStaticMesh* OAMesh = Cast<UStaticMesh>(FlagMeshPath.TryLoad()))
	{
		FlagMesh->SetStaticMesh(OAMesh);
		FlagMesh->SetRelativeScale3D(FVector::OneVector);
	}
	else if (UMaterialInstanceDynamic* MID = FlagMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"),
			TeamId == 0 ? FLinearColor(0.8f, 0.05f, 0.05f) : FLinearColor(0.1f, 0.2f, 0.9f));
	}
}

void AArenaFlag::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	if (!HasAuthority() || FlagState == EArenaFlagState::Carried)
	{
		return;
	}

	AArenaCharacter* Character = Cast<AArenaCharacter>(OtherActor);
	AArenaPlayerState* PS = Character ? Character->GetPlayerState<AArenaPlayerState>() : nullptr;
	if (!Character || Character->IsDead() || !PS || PS->TeamId == AArenaPlayerState::NoTeam)
	{
		return;
	}

	AArenaCTFGameMode* CTF = GetWorld()->GetAuthGameMode<AArenaCTFGameMode>();

	if (PS->TeamId != TeamId)
	{
		// Enemy touch: steal from home or the ground.
		PickUp(Character);
		if (CTF)
		{
			CTF->NotifyFlagEvent(FString::Printf(TEXT("%s TAKEN by %s"),
				TeamId == 0 ? TEXT("RED flag") : TEXT("BLUE flag"), *PS->GetPlayerName()));
		}
		return;
	}

	// Own team touch:
	if (FlagState == EArenaFlagState::Dropped)
	{
		ReturnHome();
		PS->SetScore(PS->GetScore() + 1); // return bonus (CTF_RECOVERY_BONUS)
		if (CTF)
		{
			CTF->NotifyFlagEvent(FString::Printf(TEXT("%s RETURNED by %s"),
				TeamId == 0 ? TEXT("RED flag") : TEXT("BLUE flag"), *PS->GetPlayerName()));
		}
	}
	else if (FlagState == EArenaFlagState::Home && CTF)
	{
		// Capture: standing at own home flag while carrying the enemy's.
		CTF->TryCapture(Character, PS);
	}
}

void AArenaFlag::PickUp(APawn* NewCarrier)
{
	GetWorldTimerManager().ClearTimer(AutoReturnTimerHandle);
	Carrier = NewCarrier;
	FlagState = EArenaFlagState::Carried;
	AttachToActor(NewCarrier, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(FVector(0.0f, 0.0f, 120.0f)); // above the backpack
	SetActorEnableCollision(false);
	OnRep_FlagState();
}

void AArenaFlag::Drop(const FVector& Location)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Carrier = nullptr;
	SetActorLocation(Location + FVector(0, 0, 50.0f));
	FlagState = EArenaFlagState::Dropped;
	SetActorEnableCollision(true);
	OnRep_FlagState();

	// Q3: dropped flags return themselves after 30s.
	GetWorldTimerManager().SetTimer(AutoReturnTimerHandle, this, &AArenaFlag::ReturnHome, 30.0f, false);
}

void AArenaFlag::ReturnHome()
{
	GetWorldTimerManager().ClearTimer(AutoReturnTimerHandle);
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Carrier = nullptr;
	SetActorLocation(HomeLocation);
	FlagState = EArenaFlagState::Home;
	SetActorEnableCollision(true);
	OnRep_FlagState();
}

void AArenaFlag::OnRep_FlagState()
{
	// TODO(polish): team-tinted material, carried waving cue, HUD flag icons.
	FlagMesh->SetVisibility(true, true);
}
