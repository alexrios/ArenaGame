// ArenaFramework
#pragma once
#include "CoreMinimal.h"

/** Keeps status and inventory beside the camera-space weapon, across viewport sizes. */
struct FArenaHUDLayout
{
	float Scale = 1.0f;
	FBox2D Status;
	FBox2D Inventory;

	static FArenaHUDLayout Make(FVector2D Viewport, float UserScale, int32 WeaponCount)
	{
		FArenaHUDLayout Result;
		const float Margin = FMath::Clamp(float(Viewport.X) * 0.01875f, 12.0f, 36.0f);
		const float InventoryWidth = FMath::Max(1, WeaponCount) * 48.0f + 16.0f;
		const float DesignWidth = FMath::Max(500.0f, InventoryWidth);
		const float Requested = FMath::Clamp(FMath::Min(float(Viewport.X) / 1280.0f,
			float(Viewport.Y) / 720.0f), 0.65f, 1.5f) * FMath::Clamp(UserScale, 0.8f, 1.3f);
		Result.Scale = FMath::Max(0.1f, FMath::Min(Requested, (float(Viewport.X) * 0.58f - 2 * Margin) / DesignWidth));
		const float S = Result.Scale;
		const float Bottom = float(Viewport.Y) - Margin;
		Result.Status = FBox2D(FVector2D(Margin, Bottom - 78 * S), FVector2D(Margin + 500 * S, Bottom));
		Result.Inventory = FBox2D(FVector2D(Margin, Result.Status.Min.Y - 76 * S),
			FVector2D(Margin + InventoryWidth * S, Result.Status.Min.Y - 8 * S));
		return Result;
	}
};
