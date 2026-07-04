// ArenaFramework

#include "Player/ArenaDebugHUD.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Attributes/ArenaHealthSet.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"
#include "Weapons/ArenaWeaponComponent.h"

void AArenaDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	const APawn* Pawn = GetOwningPawn();
	if (!Pawn || !Canvas)
	{
		return;
	}

	const FVector Velocity = Pawn->GetVelocity();
	const float LateralSpeed = Velocity.Size2D();
	const float Ups = LateralSpeed / 3.125f; // 1 qu = 3.125 uu

	const FString SpeedText = FString::Printf(TEXT("%4.0f uu/s   %4.0f ups   vz %+5.0f"),
		LateralSpeed, Ups, Velocity.Z);

	FCanvasTextItem Text(FVector2D(Canvas->SizeX * 0.5f - 120.0f, Canvas->SizeY - 60.0f),
		FText::FromString(SpeedText), GEngine->GetMediumFont(), FLinearColor::Green);
	Text.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(Text);

	// Simple center crosshair dot until the real HUD lands (M4).
	DrawRect(FLinearColor::White, Canvas->SizeX * 0.5f - 2.0f, Canvas->SizeY * 0.5f - 2.0f, 4.0f, 4.0f);

	// Health / armor from the replicated attribute sets (Q3 status cluster placeholder).
	if (const AArenaPlayerState* ArenaPS = Pawn->GetPlayerState<AArenaPlayerState>())
	{
		if (const UAbilitySystemComponent* ASC = ArenaPS->GetArenaAbilitySystemComponent())
		{
			const float Health = ASC->GetNumericAttribute(UArenaHealthSet::GetHealthAttribute());
			const float Armor = ASC->GetNumericAttribute(UArenaHealthSet::GetArmorAttribute());

			const FLinearColor HealthColor =
				Health < 25.0f ? FLinearColor::Red :
				Health < 50.0f ? FLinearColor::Yellow : FLinearColor::White;

			FCanvasTextItem Status(FVector2D(Canvas->SizeX * 0.5f - 200.0f, Canvas->SizeY - 100.0f),
				FText::FromString(FString::Printf(TEXT("HP %3.0f   AP %3.0f"), Health, Armor)),
				GEngine->GetLargeFont(), HealthColor);
			Status.EnableShadow(FLinearColor::Black);
			Canvas->DrawItem(Status);

			// Current weapon + ammo (right of the status cluster).
			if (const AArenaCharacter* Character = Cast<AArenaCharacter>(Pawn))
			{
				if (const UArenaWeaponDefinition* Weapon = Character->GetWeaponComponent()->GetCurrentWeapon())
				{
					const float Ammo = Weapon->AmmoAttribute.IsValid()
						? ASC->GetNumericAttribute(Weapon->AmmoAttribute) : -1.0f;
					const FString AmmoText = Ammo >= 0.0f
						? FString::Printf(TEXT("%s  %3.0f"), *Weapon->DisplayName.ToString(), Ammo)
						: Weapon->DisplayName.ToString();

					FCanvasTextItem WeaponItem(FVector2D(Canvas->SizeX * 0.5f + 60.0f, Canvas->SizeY - 100.0f),
						FText::FromString(AmmoText), GEngine->GetLargeFont(), FLinearColor::White);
					WeaponItem.EnableShadow(FLinearColor::Black);
					Canvas->DrawItem(WeaponItem);
				}
			}
		}
	}
}
