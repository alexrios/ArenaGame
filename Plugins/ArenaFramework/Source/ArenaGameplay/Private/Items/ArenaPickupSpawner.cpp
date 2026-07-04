// ArenaFramework

#include "Items/ArenaPickupSpawner.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Attributes/ArenaHealthSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ArenaItemDefinition.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "Player/ArenaCharacter.h"
#include "TimerManager.h"

AArenaPickupSpawner::AArenaPickupSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(10.0f); // state flips are rare

	PickupVolume = CreateDefaultSubobject<USphereComponent>(TEXT("PickupVolume"));
	SetRootComponent(PickupVolume);
	PickupVolume->InitSphereRadius(60.0f);
	PickupVolume->SetCollisionProfileName(TEXT("Trigger"));

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(PickupVolume);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemMesh->SetRelativeScale3D(FVector(0.5f));
}

void AArenaPickupSpawner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArenaPickupSpawner, bActive);
}

const UArenaItemDefinition* AArenaPickupSpawner::GetItemDefinition() const
{
	return ItemDefinition ? ItemDefinition->GetDefaultObject<UArenaItemDefinition>() : nullptr;
}

void AArenaPickupSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (const UArenaItemDefinition* Item = GetItemDefinition())
	{
		if (UStaticMesh* Mesh = Item->PickupMesh.LoadSynchronous())
		{
			ItemMesh->SetStaticMesh(Mesh);
		}
	}
}

void AArenaPickupSpawner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Q3 idle spin + bob, purely cosmetic (runs on every machine).
	if (bActive)
	{
		ItemMesh->AddLocalRotation(FRotator(0.0f, 90.0f * DeltaSeconds, 0.0f));
		const float Bob = 10.0f * FMath::Sin(2.0f * PI * GetWorld()->GetTimeSeconds() / 2.0f);
		ItemMesh->SetRelativeLocation(FVector(0.0f, 0.0f, Bob));
	}
}

void AArenaPickupSpawner::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	if (!HasAuthority() || !bActive)
	{
		return;
	}

	const AArenaCharacter* Character = Cast<AArenaCharacter>(OtherActor);
	if (!Character || Character->IsDead())
	{
		return;
	}

	if (!TryGrant(OtherActor))
	{
		return; // at cap - Q3 leaves the item in the world
	}

	// TODO(M3): pickup GameplayCue (sound/flash), global announce for majors,
	// HUD pickup message, weapon autoswitch.
	bActive = false;
	OnRep_Active();

	const UArenaItemDefinition* Item = GetItemDefinition();
	GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &AArenaPickupSpawner::Respawn,
		Item ? Item->RespawnSeconds : 35.0f, false);
}

bool AArenaPickupSpawner::TryGrant(AActor* Collector) const
{
	const UArenaItemDefinition* Item = GetItemDefinition();
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Collector);
	if (!Item || !ASC)
	{
		return false;
	}

	// Stat pickups: clamp to the item's cap; refuse at cap (BG_CanItemBeGrabbed).
	// TODO(M3): route through GE_Restore for cue hooks; ammo/powerups via GrantedEffects.
	if (Item->Stat != EArenaPickupStat::None)
	{
		const FGameplayAttribute Attribute = Item->Stat == EArenaPickupStat::Health
			? UArenaHealthSet::GetHealthAttribute()
			: UArenaHealthSet::GetArmorAttribute();

		const float Current = ASC->GetNumericAttribute(Attribute);
		const float Amount = FMath::Min(Item->Quantity, Item->StatCap - Current);
		if (Amount <= 0.0f)
		{
			return false;
		}

		ASC->ApplyModToAttribute(Attribute, EGameplayModOp::Additive, Amount);
		UE_LOG(LogTemp, Log, TEXT("[Pickup %s] granted %.0f %s to %s"), *GetName(), Amount,
			Item->Stat == EArenaPickupStat::Health ? TEXT("health") : TEXT("armor"), *GetNameSafe(Collector));
		return true;
	}

	return false;
}

void AArenaPickupSpawner::Respawn()
{
	// TODO(M3): respawn pop cue; powerup initial-spawn delay 45+/-15s; global sound.
	bActive = true;
	OnRep_Active();
}

void AArenaPickupSpawner::OnRep_Active()
{
	ItemMesh->SetVisibility(bActive, true);
	SetActorEnableCollision(bActive);
}
