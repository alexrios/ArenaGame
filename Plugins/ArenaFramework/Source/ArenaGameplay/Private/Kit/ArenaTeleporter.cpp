// ArenaFramework

#include "Kit/ArenaTeleporter.h"

#include "AbilitySystemGlobals.h"
#include "Abilities/ArenaDamageEffects.h"
#include "ArenaGameplayTags.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "NavLinkComponent.h"
#include "Player/ArenaCharacter.h"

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

	NavLink = CreateDefaultSubobject<UNavLinkComponent>(TEXT("NavLink"));
	NavLink->SetupAttachment(TriggerVolume);
}

void AArenaTeleporter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// One-way link trigger -> destination (component-relative endpoints),
	// mirroring AArenaJumpPad's pad -> apex link: the pathfinder treats the
	// teleport as a traversable edge; the overlap in NotifyActorBeginOverlap
	// does the actual teleporting. There's no equivalent path back (walking
	// out of Destination doesn't re-enter this trigger), so it stays one-way.
	if (Destination)
	{
		FNavigationLink Link;
		Link.Left = FVector::ZeroVector;
		Link.Right = GetActorTransform().InverseTransformPosition(Destination->GetActorLocation());
		Link.Direction = ENavLinkDirection::LeftToRight;
		Link.SnapRadius = 120.0f;
		Link.SnapHeight = 120.0f;
		NavLink->Links = { Link };
	}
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

	if (!Character->TeleportTo(ExitLocation, ExitRotation))
	{
		return;
	}

	Telefrag(Character, ExitLocation);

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

void AArenaTeleporter::Telefrag(const ACharacter* Teleporting, const FVector& ExitLocation) const
{
	const float KillRadius = Teleporting->GetCapsuleComponent()->GetScaledCapsuleRadius() * 2.0f;
	FGameplayTagContainer DamageTags;
	DamageTags.AddTag(ArenaGameplayTags::Damage_NoProtection);

	for (TActorIterator<AArenaCharacter> It(GetWorld()); It; ++It)
	{
		AArenaCharacter* Victim = *It;
		if (Victim == Teleporting || Victim->IsDead())
		{
			continue;
		}
		if (FVector::DistSquared(Victim->GetActorLocation(), ExitLocation) > FMath::Square(KillRadius))
		{
			continue;
		}
		UArenaCombatStatics::ApplyArenaDamage(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim),
			nullptr, 100000.0f, ArenaGameplayTags::Mod_Telefrag, DamageTags);
	}
}
