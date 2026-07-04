// ArenaFramework

#include "Kit/ArenaMoverPlatform.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/GameStateBase.h"

AArenaMoverPlatform::AArenaMoverPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false; // pose derives from synchronized time on every machine

	PlatformMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatformMesh"));
	SetRootComponent(PlatformMesh);
	PlatformMesh->SetMobility(EComponentMobility::Movable);
	PlatformMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AArenaMoverPlatform::BeginPlay()
{
	Super::BeginPlay();
	InitialLocation = GetActorLocation();
	InitialRotation = GetActorRotation();
}

double AArenaMoverPlatform::GetSynchronizedTime() const
{
	// Server world time is replicated to clients by GameState - every machine
	// evaluates the same pose for the same instant.
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		return GameState->GetServerWorldTimeSeconds();
	}
	return GetWorld()->GetTimeSeconds();
}

void AArenaMoverPlatform::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const double Time = GetSynchronizedTime() + PhaseOffset;

	switch (Mode)
	{
	case EArenaMoverMode::Loop:
	{
		// Smooth 0..1..0 over Period: cosine ease both ways, no velocity snap.
		const double Alpha = 0.5 * (1.0 - FMath::Cos(2.0 * UE_DOUBLE_PI * Time / Period));
		SetActorLocation(InitialLocation + MoveOffset * static_cast<float>(Alpha));
		break;
	}
	case EArenaMoverMode::Rotate:
	{
		const double Yaw = FMath::Fmod(Time / Period, 1.0) * 360.0;
		SetActorRotation(FRotator(InitialRotation.Pitch, InitialRotation.Yaw + static_cast<float>(Yaw), InitialRotation.Roll));
		break;
	}
	}
}
