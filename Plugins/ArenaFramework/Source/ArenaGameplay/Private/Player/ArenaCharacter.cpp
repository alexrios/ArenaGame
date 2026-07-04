// ArenaFramework

#include "Player/ArenaCharacter.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Player/ArenaPlayerState.h"

AArenaCharacter::AArenaCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UArenaCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;

	// Q3 player box 30x30x56 qu at 1 qu = 3.125 uu -> ~94 wide, 175 tall.
	// Capsule R42 inscribes the box width; widen toward 46 if doorways snag (M1).
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 88.0f);

	// Q3 eye height: 26 qu above origin -> 156 uu above floor -> 68 above capsule center.
	BaseEyeHeight = 68.0f;
	CrouchedEyeHeight = 50.0f;
}

UAbilitySystemComponent* AArenaCharacter::GetAbilitySystemComponent() const
{
	const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>();
	return ArenaPS ? ArenaPS->GetArenaAbilitySystemComponent() : nullptr;
}

UArenaCharacterMovementComponent* AArenaCharacter::GetArenaMovementComponent() const
{
	return Cast<UArenaCharacterMovementComponent>(GetCharacterMovement());
}

void AArenaCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilityActorInfo();
}

void AArenaCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitAbilityActorInfo();
}

void AArenaCharacter::InitAbilityActorInfo()
{
	if (AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		ArenaPS->GetArenaAbilitySystemComponent()->InitAbilityActorInfo(ArenaPS, this);
	}
}
