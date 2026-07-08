// ArenaFramework

#pragma once

#include "Player/ArenaDebugHUD.h"
#include "ArenaGameHUD.generated.h"

class UUserWidget;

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

protected:
	// Key bindings attach lazily: the PC's InputComponent doesn't exist yet at
	// HUD BeginPlay time.
	void EnsureInputBound();
	void SetMenuInput(bool bMenuOpen, UUserWidget* Focus);
	void UpdateEndGameScreen();

	bool bInputBound = false;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> EndGameScreen;
};
