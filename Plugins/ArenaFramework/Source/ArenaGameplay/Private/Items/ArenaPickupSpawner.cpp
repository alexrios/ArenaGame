// ArenaFramework

#include "Items/ArenaPickupSpawner.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Attributes/ArenaHealthSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ArenaItemDefinition.h"
#include "Data/ArenaWeaponDefinition.h"
#include "GameFramework/Character.h"
#include "GameplayEffect.h"
#include "Kismet/GameplayStatics.h"
#include "Audio/ArenaAudio.h"
#include "Sound/SoundBase.h"
#include "Net/UnrealNetwork.h"
#include "Player/ArenaCharacter.h"
#include "TimerManager.h"
#include "Weapons/ArenaWeaponComponent.h"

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

	// Ammo boxes: +Quantity, hard cap 200, refuse when full.
	if (Item->AmmoAttribute.IsValid())
	{
		const float Current = ASC->GetNumericAttribute(Item->AmmoAttribute);
		const float Amount = FMath::Min(Item->Quantity, 200.0f - Current);
		if (Amount <= 0.0f)
		{
			return false;
		}
		ASC->ApplyModToAttribute(Item->AmmoAttribute, EGameplayModOp::Additive, Amount);
		return true;
	}

	// Weapon pickups: grant the weapon; ammo tops up TO the weapon quantity
	// (Pickup_Weapon, g_items.c:235-273 FFA rule, min +1 shot).
	if (Item->GrantWeapon)
	{
		const AArenaCharacter* Character = Cast<AArenaCharacter>(Collector);
		UArenaWeaponComponent* WeaponComp = Character ? Character->GetWeaponComponent() : nullptr;
		if (!WeaponComp)
		{
			return false;
		}

		const UArenaWeaponDefinition* Weapon = Item->GrantWeapon->GetDefaultObject<UArenaWeaponDefinition>();
		const bool bHadWeapon = WeaponComp->HasWeapon(Item->GrantWeapon);

		float AmmoGranted = 0.0f;
		if (Weapon->AmmoAttribute.IsValid())
		{
			const float Current = ASC->GetNumericAttribute(Weapon->AmmoAttribute);
			AmmoGranted = FMath::Max(Weapon->WeaponPickupAmmo - Current, bHadWeapon ? 0.0f : 1.0f);
			AmmoGranted = FMath::Min(AmmoGranted, 200.0f - Current);
		}

		if (bHadWeapon && AmmoGranted <= 0.0f)
		{
			return false; // owned + full: leave it (Q3)
		}

		if (AmmoGranted > 0.0f)
		{
			ASC->ApplyModToAttribute(Weapon->AmmoAttribute, EGameplayModOp::Additive, AmmoGranted);
		}
		if (!bHadWeapon)
		{
			WeaponComp->AddWeapon(Item->GrantWeapon);
		}
		UE_LOG(LogTemp, Log, TEXT("[Pickup %s] granted weapon %s (+%.0f ammo) to %s"), *GetName(),
			*Weapon->DisplayName.ToString(), AmmoGranted, *GetNameSafe(Collector));
		return true;
	}

	// Powerups etc.: apply the definition's GameplayEffects (duration handled by GAS).
	if (!Item->GrantedEffects.IsEmpty())
	{
		for (const TSubclassOf<UGameplayEffect>& EffectClass : Item->GrantedEffects)
		{
			if (EffectClass)
			{
				const FGameplayEffectSpecHandle Spec =
					ASC->MakeOutgoingSpec(EffectClass, 1.0f, ASC->MakeEffectContext());
				if (Spec.IsValid())
				{
					const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
					UE_LOG(LogTemp, Verbose, TEXT("[Pickup %s] effect %s -> valid=%d applied=%d dur=%.1f"),
						*GetName(), *EffectClass->GetName(), Handle.IsValid(),
						Handle.WasSuccessfullyApplied(), Spec.Data->GetDuration());
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[Pickup %s] applied %d effect(s) to %s"), *GetName(),
			Item->GrantedEffects.Num(), *GetNameSafe(Collector));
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

	// Pickup/respawn audio on every machine off the one replicated state flip.
	if (HasActorBegunPlay() && bActive != bLastActiveState)
	{
		if (const UArenaItemDefinition* Item = GetItemDefinition())
		{
			const TSoftObjectPtr<USoundBase>& Sound = bActive ? Item->RespawnSound : Item->PickupSound;
			if (USoundBase* Loaded = Sound.LoadSynchronous())
			{
				ArenaAudio::PlayWorld(this, Loaded, GetActorLocation());
			}
		}
	}
	bLastActiveState = bActive;
}
