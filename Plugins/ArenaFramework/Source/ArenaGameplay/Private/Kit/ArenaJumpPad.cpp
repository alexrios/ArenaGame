// ArenaFramework

#include "Kit/ArenaJumpPad.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "NavLinkComponent.h"

AArenaJumpPad::AArenaJumpPad()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false; // placed in maps; launch computed identically everywhere

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	SetRootComponent(TriggerVolume);
	TriggerVolume->SetBoxExtent(FVector(100.0f, 100.0f, 25.0f));
	TriggerVolume->SetCollisionProfileName(TEXT("Trigger"));

	PadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadMesh"));
	PadMesh->SetupAttachment(TriggerVolume);
	PadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NavLink = CreateDefaultSubobject<UNavLinkComponent>(TEXT("NavLink"));
	NavLink->SetupAttachment(TriggerVolume);
}

void AArenaJumpPad::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// One-way link pad -> apex (component-relative endpoints). The pathfinder
	// treats the arc as walkable; the overlap launch does the actual flying.
	if (ApexTarget)
	{
		FNavigationLink Link;
		Link.Left = FVector::ZeroVector;
		Link.Right = GetActorTransform().InverseTransformPosition(ApexTarget->GetActorLocation());
		Link.Direction = ENavLinkDirection::LeftToRight;
		Link.SnapRadius = 120.0f;
		Link.SnapHeight = 80.0f;
		NavLink->Links = { Link };
	}
}

void AArenaJumpPad::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character || !ApexTarget)
	{
		return;
	}

	// Run on authority and on the predicting owner; both compute the same launch.
	if (!HasAuthority() && !Character->IsLocallyControlled())
	{
		return;
	}

	const UArenaCharacterMovementComponent* MoveComp =
		Cast<UArenaCharacterMovementComponent>(Character->GetCharacterMovement());
	const float Gravity = MoveComp ? FMath::Abs(MoveComp->GetGravityZ()) : 2500.0f;

	const FVector Launch = SolveLaunchVelocity(Character->GetActorLocation(), ApexTarget->GetActorLocation(), Gravity);

	// Q3 semantics: REPLACE velocity (both XY and Z overridden).
	Character->LaunchCharacter(Launch, true, true);
}

FVector AArenaJumpPad::SolveLaunchVelocity(const FVector& StartLocation, const FVector& Apex, float Gravity)
{
	// AimAtTarget (g_trigger.c:160): time to apex from height difference, then
	// horizontal speed = distance / time.
	const float Height = FMath::Max(Apex.Z - StartLocation.Z, 1.0f);
	const float Time = FMath::Sqrt(2.0f * Height / FMath::Max(Gravity, 1.0f));

	FVector Horizontal = Apex - StartLocation;
	Horizontal.Z = 0.0f;

	FVector Launch = Horizontal / Time;
	Launch.Z = Gravity * Time;
	return Launch;
}
