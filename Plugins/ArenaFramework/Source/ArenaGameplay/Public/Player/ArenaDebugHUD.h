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
	void DrawScoreboard();
	void DrawResults();

	void DrawTextLine(const FString& Text, float X, float Y, const FLinearColor& Color, bool bLarge = false, bool bCenterX = false);
};
