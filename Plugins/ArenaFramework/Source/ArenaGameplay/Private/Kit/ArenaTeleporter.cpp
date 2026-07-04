// ArenaFramework

#include "Kit/ArenaTeleporter.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Movement/ArenaCharacterMovementComponent.h"

AArenaTeleportDestination::AArenaTeleportDestination()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	DirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("DirectionArrow"));
	DirectionArrow->SetupAttachment(Root);
	DirectionArrow->ArrowLength = 100.0f;
}

AArenaTeleporter::AArenaTeleporter()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	SetRootComponent(TriggerVolume);
	TriggerVolume->SetBoxExtent(FVector(75.0f, 75.0f, 120.0f));
	TriggerVolume->SetCollisionProfileName(TEXT("Trigger"));
}

void AArenaTeleporter::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	// Server-authoritative teleport; CMC reconciles the client with one snap.
	if (!HasAuthority() || !Destination)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character)
	{
		return;
	}

	const FRotator ExitRotation(0.0f, Destination->GetActorRotation().Yaw, 0.0f);
	const FVector ExitLocation = Destination->GetActorLocation() +
		FVector(0.0f, 0.0f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	// TODO(M2): telefrag anything overlapping the exit (G_KillBox, MOD_TELEFRAG).

	if (!Character->TeleportTo(ExitLocation, ExitRotation))
	{
		return;
	}

	if (AController* Controller = Character->GetController())
	{
		Controller->SetControlRotation(ExitRotation);
	}

	if (UArenaCharacterMovementComponent* MoveComp =
		Cast<UArenaCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		// Q3: spit the player out at ExitSpeed along the destination facing.
		MoveComp->Velocity = ExitRotation.Vector() * ExitSpeed;
		MoveComp->SetMovementMode(MOVE_Falling);
		MoveComp->StartFrictionLockout(ExitFrictionLockout);
	}
}
