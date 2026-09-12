// ArenaFramework

#pragma once

#include "GameFramework/HUD.h"
#include "ArenaDebugHUD.generated.h"

/**
 * Canvas HUD v1 (the UMG/CommonUI pass replaces this later): status cluster
 * (HP/AP, weapon+ammo), ups readout, match clock + score line, kill feed,
 * center frag messages, hold-Tab scoreboard, and the intermission results.
 */
UCLASS()
class ARENAGAMEPLAY_API AArenaDebugHUD : public AHUD
{
	GENERATED_BODY()
	float SmoothedFrameMs = 8.33f;
	float TrainingPeakSpeed = 0, TrainingTakeoffSpeed = 0, TrainingLandingGain = 0;
	bool bTrainingWasAir = false;

public:
	virtual void DrawHUD() override;

	bool bShowScoreboard = false;

	// Set by ClientHitConfirm; the hitmarker draws briefly after.
	float LastHitConfirmTime = -100.0f;

protected:
	// Subclasses that show a UMG end-game screen keep the canvas scoreboard but
	// drop the painted winner/restart text.
	bool bUseCanvasResults = true;

	void DrawStatusCluster(const APawn* Pawn);
	void DrawMatchInfo();
	void DrawKillFeed();
	FString FitHudText(const FString& Text, float Width, float Size) const;
	virtual void DrawScoreboard();
	void DrawResults();

	void DrawHudLabel(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bCenter = false);
	void DrawTextLine(const FString& Text, float X, float Y, const FLinearColor& Color, bool bLarge = false, bool bCenterX = false);

	// Lazy texture cache (icons/crosshairs/portraits, Tools/stage_oa_assets.py
	// TEXTURES2D) - loaded once per HUD instance, not per-frame.
	UTexture2D* GetCachedTexture(const FString& AssetPath);
	void DrawIcon(UTexture2D* Texture, float X, float Y, float Size, const FLinearColor& Tint = FLinearColor::White);

	void DrawCrosshair();
	void DrawWeaponBar(const APawn* Pawn);

private:
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> TextureCache;
};
