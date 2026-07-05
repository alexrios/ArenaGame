// ArenaFramework

#include "Weapons/ArenaWeaponComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Attributes/ArenaCombatSet.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Net/UnrealNetwork.h"

UArenaWeaponComponent::UArenaWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UArenaWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetOwnerRole() == ROLE_Authority && Weapons.IsEmpty())
	{
		Weapons = DefaultWeapons;
		// Q3 spawns holding the Machinegun, not the Gauntlet: equip the last slot.
		CurrentWeaponIndex = FMath::Max(0, Weapons.Num() - 1);
	}
	OnCurrentWeaponChanged.Broadcast();
}

void UArenaWeaponComponent::OnRep_CurrentWeapon()
{
	OnCurrentWeaponChanged.Broadcast();
}

void UArenaWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UArenaWeaponComponent, CurrentWeaponIndex);
	DOREPLIFETIME(UArenaWeaponComponent, Weapons);
}

const UArenaWeaponDefinition* UArenaWeaponComponent::GetCurrentWeapon() const
{
	if (Weapons.IsValidIndex(CurrentWeaponIndex) && Weapons[CurrentWeaponIndex])
	{
		return Weapons[CurrentWeaponIndex]->GetDefaultObject<UArenaWeaponDefinition>();
	}
	return nullptr;
}

bool UArenaWeaponComponent::HasWeapon(TSubclassOf<UArenaWeaponDefinition> WeaponClass) const
{
	return Weapons.Contains(WeaponClass);
}

void UArenaWeaponComponent::AddWeapon(TSubclassOf<UArenaWeaponDefinition> WeaponClass, bool bAutoEquip)
{
	if (GetOwnerRole() != ROLE_Authority || !WeaponClass || Weapons.Contains(WeaponClass))
	{
		return;
	}

	Weapons.Add(WeaponClass);
	Weapons.Sort([](const TSubclassOf<UArenaWeaponDefinition>& A, const TSubclassOf<UArenaWeaponDefinition>& B)
	{
		return A->GetDefaultObject<UArenaWeaponDefinition>()->WeaponSlot <
			B->GetDefaultObject<UArenaWeaponDefinition>()->WeaponSlot;
	});

	if (bAutoEquip)
	{
		CurrentWeaponIndex = Weapons.IndexOfByKey(WeaponClass);
	}
	OnCurrentWeaponChanged.Broadcast();
}

void UArenaWeaponComponent::EquipWeapon(TSubclassOf<UArenaWeaponDefinition> WeaponClass)
{
	const int32 Index = Weapons.IndexOfByKey(WeaponClass);
	if (Index != INDEX_NONE)
	{
		SetWeaponIndex(Index);
	}
}

void UArenaWeaponComponent::SelectNextWeapon()
{
	SetWeaponIndex((CurrentWeaponIndex + 1) % FMath::Max(Weapons.Num(), 1));
}

void UArenaWeaponComponent::SelectPrevWeapon()
{
	const int32 Num = FMath::Max(Weapons.Num(), 1);
	SetWeaponIndex((CurrentWeaponIndex - 1 + Num) % Num);
}

void UArenaWeaponComponent::SetWeaponIndex(int32 NewIndex)
{
	if (!Weapons.IsValidIndex(NewIndex) || NewIndex == CurrentWeaponIndex)
	{
		return;
	}

	ApplySwitchLockout(CurrentWeaponIndex, NewIndex);
	CurrentWeaponIndex = NewIndex; // local echo for responsiveness; server value replicates
	OnCurrentWeaponChanged.Broadcast();
	if (GetOwnerRole() != ROLE_Authority)
	{
		ServerSetWeaponIndex(NewIndex);
	}
}

void UArenaWeaponComponent::ServerSetWeaponIndex_Implementation(int32 NewIndex)
{
	if (Weapons.IsValidIndex(NewIndex) && NewIndex != CurrentWeaponIndex)
	{
		ApplySwitchLockout(CurrentWeaponIndex, NewIndex);
		CurrentWeaponIndex = NewIndex;
		OnCurrentWeaponChanged.Broadcast();
	}
}

void UArenaWeaponComponent::ApplySwitchLockout(int32 OldIndex, int32 NewIndex)
{
	// Q3 bg_pmove.c: lower the old weapon (PutDownTime), then raise the new
	// one (RaiseTime) - no firing until both have played out.
	const float PutDown = (Weapons.IsValidIndex(OldIndex) && Weapons[OldIndex])
		? Weapons[OldIndex]->GetDefaultObject<UArenaWeaponDefinition>()->PutDownTime : 0.0f;
	const float Raise = (Weapons.IsValidIndex(NewIndex) && Weapons[NewIndex])
		? Weapons[NewIndex]->GetDefaultObject<UArenaWeaponDefinition>()->RaiseTime : 0.0f;
	FireLockedUntil = GetWorld()->GetTimeSeconds() + PutDown + Raise;
}

bool UArenaWeaponComponent::CanFire() const
{
	const UArenaWeaponDefinition* Weapon = GetCurrentWeapon();
	if (!Weapon)
	{
		return false;
	}

	// Haste: fire interval / 1.3 (Q3 scales addTime, bg_pmove.c:1701).
	float Interval = Weapon->FireInterval;
	if (const UAbilitySystemComponent* ASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		const float SpeedMult = ASC->GetNumericAttribute(UArenaCombatSet::GetSpeedMultiplierAttribute());
		if (SpeedMult > 1.0f)
		{
			Interval /= SpeedMult;
		}
	}

	const float Now = GetWorld()->GetTimeSeconds();
	return Now >= FireLockedUntil && Now - LastFireTime >= Interval;
}

void UArenaWeaponComponent::NotifyFired()
{
	LastFireTime = GetWorld()->GetTimeSeconds();
}

void UArenaWeaponComponent::NotifyDryFire()
{
	FireLockedUntil = GetWorld()->GetTimeSeconds() + 0.5f;

	// Autoswitch: highest-slot owned weapon that can actually fire (weapons are
	// kept sorted by slot). Gauntlet has no ammo attribute, so it always qualifies.
	const UAbilitySystemComponent* ASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	for (int32 i = Weapons.Num() - 1; i >= 0; --i)
	{
		const UArenaWeaponDefinition* Def = Weapons[i]->GetDefaultObject<UArenaWeaponDefinition>();
		if (!Def->AmmoAttribute.IsValid() ||
			(ASC && ASC->GetNumericAttribute(Def->AmmoAttribute) >= Def->AmmoPerShot))
		{
			SetWeaponIndex(i);
			break;
		}
	}
}
