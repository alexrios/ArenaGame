// ArenaFramework

#include "Player/ArenaPlayerState.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Abilities/ArenaPeriodicEffects.h"
#include "Attributes/ArenaHealthSet.h"
#include "Attributes/ArenaCombatSet.h"
#include "Attributes/ArenaAmmoSet.h"
#include "Net/UnrealNetwork.h"

AArenaPlayerState::AArenaPlayerState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UArenaAbilitySystemComponent>(TEXT("AbilitySystemComponent"));

	HealthSet = CreateDefaultSubobject<UArenaHealthSet>(TEXT("HealthSet"));
	CombatSet = CreateDefaultSubobject<UArenaCombatSet>(TEXT("CombatSet"));
	AmmoSet = CreateDefaultSubobject<UArenaAmmoSet>(TEXT("AmmoSet"));

	// PlayerState defaults to 1 Hz updates - far too slow for GAS-owned gameplay state.
	SetNetUpdateFrequency(30.0f);
}

void AArenaPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArenaPlayerState, Kills);
	DOREPLIFETIME(AArenaPlayerState, Deaths);
	DOREPLIFETIME(AArenaPlayerState, TeamId);
	DOREPLIFETIME(AArenaPlayerState, DuelQueueIndex);
	DOREPLIFETIME(AArenaPlayerState, CharacterModel);
}

UAbilitySystemComponent* AArenaPlayerState::GetAbilitySystemComponent() const
{
	return GetArenaAbilitySystemComponent();
}

void AArenaPlayerState::SetTeamId(uint8 NewTeamId)
{
	TeamId = NewTeamId;
	OnCharacterInfoChanged.Broadcast();
}

void AArenaPlayerState::OnRep_TeamId()
{
	OnCharacterInfoChanged.Broadcast();
}

void AArenaPlayerState::SetCharacterModel(FName NewModel)
{
	CharacterModel = NewModel;
	OnCharacterInfoChanged.Broadcast();
}

void AArenaPlayerState::OnRep_CharacterModel()
{
	OnCharacterInfoChanged.Broadcast();
}

void AArenaPlayerState::ResetSpawnAttributes()
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return;
	}

	// Death drops running powerups (Q3 TossClientItems): strip every
	// duration-based GE (Quad/Haste/Regen); the infinite decay heartbeat stays.
	FGameplayEffectQuery PowerupQuery;
	PowerupQuery.CustomMatchDelegate.BindLambda([](const FActiveGameplayEffect& Effect)
	{
		return Effect.GetDuration() > 0.0f;
	});
	AbilitySystemComponent->RemoveActiveEffects(PowerupQuery);

	AbilitySystemComponent->SetNumericAttributeBase(
		UArenaHealthSet::GetMaxHealthAttribute(), 100.0f);
	AbilitySystemComponent->SetNumericAttributeBase(
		UArenaHealthSet::GetHealthAttribute(), 125.0f); // g_client.c: maxhealth + 25
	AbilitySystemComponent->SetNumericAttributeBase(
		UArenaHealthSet::GetArmorAttribute(), 0.0f);

	// Q3 spawn loadout: Gauntlet + MG with 100 bullets; the rest comes from pickups.
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetBulletsAttribute(), 100.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetShellsAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetGrenadesAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetRocketsAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetLightningAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetSlugsAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(UArenaAmmoSet::GetCellsAttribute(), 0.0f);

	// Diagnostics: trace GE removals with timing (verbose).
	if (!bDecayApplied)
	{
		AbilitySystemComponent->OnAnyGameplayEffectRemovedDelegate().AddLambda(
			[World = TWeakObjectPtr<UWorld>(GetWorld())](const FActiveGameplayEffect& Effect)
		{
			UE_LOG(LogTemp, Verbose, TEXT("[GE-REMOVED] %s at world=%.1f started=%.1f duration=%.1f"),
				*GetNameSafe(Effect.Spec.Def), World.IsValid() ? World->GetTimeSeconds() : -1.0f,
				Effect.StartWorldTime, Effect.GetDuration());
		});
	}

	// The 1 Hz over-max decay heartbeat (spawn bonus + Mega drain), once per ASC.
	if (!bDecayApplied)
	{
		const FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(
			UArenaGE_OverMaxDecay::StaticClass(), 1.0f, AbilitySystemComponent->MakeEffectContext());
		if (Spec.IsValid())
		{
			AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data);
			bDecayApplied = true;
		}
	}

	HealthSet->ResetSpawnState();
}
