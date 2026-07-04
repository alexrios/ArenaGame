// ArenaFramework

#include "Kit/ArenaHurtVolume.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

AArenaHurtVolume::AArenaHurtVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false; // server applies damage; results replicate via attributes (M2)

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	SetRootComponent(TriggerVolume);
	TriggerVolume->SetBoxExtent(FVector(200.0f, 200.0f, 100.0f));
	TriggerVolume->SetCollisionProfileName(TEXT("Trigger"));
}

void AArenaHurtVolume::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	if (!HasAuthority() || !Cast<ACharacter>(OtherActor))
	{
		return;
	}

	Victims.AddUnique(OtherActor);

	if (bInstantKill)
	{
		// TODO(M2): apply lethal GE with Arena.Damage.NoProtection + MOD_TRIGGER_HURT.
		UE_LOG(LogTemp, Log, TEXT("[ArenaHurtVolume] %s entered kill volume %s (instant kill pending M2 damage pipeline)"),
			*GetNameSafe(OtherActor), *GetName());
		return;
	}

	if (Victims.Num() == 1)
	{
		HurtTick(); // Q3 hurts on first touch, then every interval
		GetWorldTimerManager().SetTimer(HurtTimerHandle, this, &AArenaHurtVolume::HurtTick, TickInterval, true);
	}
}

void AArenaHurtVolume::NotifyActorEndOverlap(AActor* OtherActor)
{
	Super::NotifyActorEndOverlap(OtherActor);

	if (!HasAuthority())
	{
		return;
	}

	Victims.Remove(OtherActor);
	if (Victims.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(HurtTimerHandle);
	}
}

void AArenaHurtVolume::HurtTick()
{
	Victims.RemoveAll([](const AActor* Actor) { return !IsValid(Actor); });

	for (AActor* Victim : Victims)
	{
		// TODO(M2): apply damage GE (Arena.Damage.NoArmor per Q3 trigger_hurt).
		UE_LOG(LogTemp, Log, TEXT("[ArenaHurtVolume] %s takes %.0f damage from %s (GE application pending M2)"),
			*GetNameSafe(Victim), DamagePerTick, *GetName());
	}
}
