// ArenaFramework

#include "Kit/ArenaHurtVolume.h"

#include "AbilitySystemGlobals.h"
#include "Abilities/ArenaDamageEffects.h"
#include "ArenaGameplayTags.h"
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

	// Animated skeletal meshes thrash per-bone Begin/End overlaps; only the
	// actor's FIRST entry counts, or the immediate tick below re-fires per bone.
	if (Victims.Contains(OtherActor))
	{
		return;
	}
	Victims.Add(OtherActor);
	UE_LOG(LogTemp, Verbose, TEXT("[HurtVolume %s] BEGIN %s (victims=%d)"), *GetName(), *GetNameSafe(OtherActor), Victims.Num());

	if (bInstantKill)
	{
		// Void volumes: bypass everything (Q3 dmg 9999 + DAMAGE_NO_PROTECTION).
		FGameplayTagContainer DamageTags;
		DamageTags.AddTag(ArenaGameplayTags::Damage_NoProtection);
		UArenaCombatStatics::ApplyArenaDamage(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OtherActor),
			nullptr, 100000.0f, ArenaGameplayTags::Mod_TriggerHurt, DamageTags);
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

	// Per-bone End events fire while the actor is still inside; only release the
	// victim when no component overlap remains.
	if (TriggerVolume->IsOverlappingActor(OtherActor))
	{
		return;
	}

	Victims.Remove(OtherActor);
	UE_LOG(LogTemp, Verbose, TEXT("[HurtVolume %s] END %s (victims=%d)"), *GetName(), *GetNameSafe(OtherActor), Victims.Num());
	if (Victims.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(HurtTimerHandle);
	}
}

void AArenaHurtVolume::HurtTick()
{
	Victims.RemoveAll([](const AActor* Actor) { return !IsValid(Actor); });

	FGameplayTagContainer DamageTags;
	DamageTags.AddTag(ArenaGameplayTags::Damage_NoArmor); // Q3 hurt triggers bypass armor

	for (AActor* Victim : Victims)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[HurtVolume %s] TICK -> %s"), *GetName(), *GetNameSafe(Victim));
		UArenaCombatStatics::ApplyArenaDamage(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim),
			nullptr, DamagePerTick, ArenaGameplayTags::Mod_TriggerHurt, DamageTags);
	}
}
