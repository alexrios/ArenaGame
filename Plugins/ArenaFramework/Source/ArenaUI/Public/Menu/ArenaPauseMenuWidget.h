// ArenaFramework

#pragma once

#include "Menu/ArenaPanelWidget.h"
#include "ArenaPauseMenuWidget.generated.h"

/**
 * In-match menu (Escape). Nothing actually pauses - this is multiplayer - it
 * is an input-capturing overlay: Resume / Main Menu / Quit.
 */
UCLASS()
class ARENAUI_API UArenaPauseMenuWidget : public UArenaPanelWidget
{
	GENERATED_BODY()

public:
	UArenaPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void BuildPanel(UVerticalBox* Column) override;

	// Escape closes the menu again while UI input mode holds the keyboard.
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION() void OnResume();
	UFUNCTION() void OnResetTraining();
};
