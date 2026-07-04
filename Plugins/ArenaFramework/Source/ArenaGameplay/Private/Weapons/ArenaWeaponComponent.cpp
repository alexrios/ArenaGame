// ArenaFramework

#include "Weapons/ArenaWeaponComponent.h"

#include "Data/ArenaWeaponDefinition.h"
#include "Net/UnrealNetwork.h"

UArenaWeaponComponent::UArenaWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UArenaWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UArenaWeaponComponent, CurrentWeaponIndex);
}

const UArenaWeaponDefinition* UArenaWeaponComponent::GetCurrentWeapon() const
{
	if (DefaultWeapons.IsValidIndex(CurrentWeaponIndex) && DefaultWeapons[CurrentWeaponIndex])
	{
		return DefaultWeapons[CurrentWeaponIndex]->GetDefaultObject<UArenaWeaponDefinition>();
	}
	return nullptr;
}

void UArenaWeaponComponent::SelectNextWeapon()
{
	SetWeaponIndex((CurrentWeaponIndex + 1) % FMath::Max(DefaultWeapons.Num(), 1));
}

void UArenaWeaponComponent::SelectPrevWeapon()
{
	const int32 Num = FMath::Max(DefaultWeapons.Num(), 1);
	SetWeaponIndex((CurrentWeaponIndex - 1 + Num) % Num);
}

void UArenaWeaponComponent::SetWeaponIndex(int32 NewIndex)
{
	if (!DefaultWeapons.IsValidIndex(NewIndex))
	{
		return;
	}

	CurrentWeaponIndex = NewIndex; // local echo for responsiveness; server value replicates
	if (GetOwnerRole() != ROLE_Authority)
	{
		ServerSetWeaponIndex(NewIndex);
	}
}

void UArenaWeaponComponent::ServerSetWeaponIndex_Implementation(int32 NewIndex)
{
	if (DefaultWeapons.IsValidIndex(NewIndex))
	{
		CurrentWeaponIndex = NewIndex;
	}
}

bool UArenaWeaponComponent::CanFire() const
{
	const UArenaWeaponDefinition* Weapon = GetCurrentWeapon();
	if (!Weapon)
	{
		return false;
	}
	return GetWorld()->GetTimeSeconds() - LastFireTime >= Weapon->FireInterval;
}

void UArenaWeaponComponent::NotifyFired()
{
	LastFireTime = GetWorld()->GetTimeSeconds();
}
