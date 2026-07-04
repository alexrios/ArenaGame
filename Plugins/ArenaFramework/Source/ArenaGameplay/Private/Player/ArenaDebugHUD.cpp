// ArenaFramework

#include "Player/ArenaDebugHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"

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
}
