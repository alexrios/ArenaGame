// ArenaFramework

#pragma once

#include "Player/ArenaDebugHUD.h"
#include "ArenaGameHUD.generated.h"

class UUserWidget;
class UArenaScoreboardPanelWidget;

/**
 * Match HUD: the canvas debug HUD plus the UMG flow overlays - Escape (or P
 * in PIE, where Escape ends the session) opens the in-match menu, and the
 * intermission automatically shows the end-game screen. Wired into the game
 * modes via ArenaDeveloperSettings::MatchHUDClassOverride.
 */
UCLASS()
class ARENAUI_API AArenaGameHUD : public AArenaDebugHUD
{
	GENERATED_BODY()

public:
	AArenaGameHUD();

	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

	void TogglePauseMenu();
	void ClosePauseMenu();

	// Registers the currently-open Settings overlay (opened fire-and-forget by
	// ArenaPanelWidget::OpenSettings, z-order 30, above PauseMenu/EndGameScreen
	// at 10) so an automatic match-end HUD transition can close it instead of
	// leaving it visually stranded above a swapped-out panel with no focus.
	void RegisterSettingsOverlay(UUserWidget* Settings);

protected:
	// Key bindings attach lazily: the PC's InputComponent doesn't exist yet at
	// HUD BeginPlay time.
	void EnsureInputBound();
	void SetMenuInput(bool bMenuOpen, UUserWidget* Focus);
	void UpdateEndGameScreen();
	void UpdateScoreboard();
	void ScoreboardPageUp();
	void ScoreboardPageDown();
	virtual void DrawScoreboard() override; // UMG owns the table

	UPROPERTY(Transient)
	TObjectPtr<UArenaScoreboardPanelWidget> Scoreboard;

	bool bInputBound = false;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> EndGameScreen;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ActiveSettings;
};
