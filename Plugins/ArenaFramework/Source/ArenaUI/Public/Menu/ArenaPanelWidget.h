// ArenaFramework

#pragma once

#include "Blueprint/UserWidget.h"
#include "ArenaPanelWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;

/**
 * Base for the pure-C++ menu panels (main menu, pause, end-game): a centered
 * column over an optional dimmed backdrop, with button/title factories and the
 * shared leave-the-match actions.
 */
UCLASS(Abstract)
class ARENAUI_API UArenaPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Shared leave-the-match actions (public: subclasses bind them by name).
	// Host: tears the session down back to the front end; client: local travel.
	UFUNCTION() void ReturnToMainMenu();
	UFUNCTION() void QuitGame();

	// Opens the settings overlay above this panel.
	UFUNCTION() void OpenSettings();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	// Subclasses fill the centered column.
	virtual void BuildPanel(UVerticalBox* Column) {}

	// Overlays (pause/end-game) dim the game behind them.
	bool bDimBackground = false;
	bool bFramePanel = false;
	float PanelWidth = 440.0f;
	ESlateVisibility OwningPanelVisibility = ESlateVisibility::Visible;

	UVerticalBox* ConstructRootColumn();
	void StyleActionButton(UButton* Button, UTextBlock* Text, bool bCompact = false);
	UButton* MakeButton(UVerticalBox* Parent, const FString& Label, FName Handler);
	void AddTitle(UVerticalBox* Parent, const FString& Text, int32 FontSize = 36);

	// Set on the settings overlay by OpenSettings() so it can hand keyboard
	// focus back to whichever panel opened it once closed - RemoveFromParent()
	// alone leaves Slate's focus target dangling (nothing gets it) until the
	// player clicks something.
	UPROPERTY(Transient) TWeakObjectPtr<UUserWidget> OwningPanel;
};
