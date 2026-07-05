// ArenaFramework

#pragma once

#include "Menu/ArenaPanelWidget.h"
#include "ArenaEndGameWidget.generated.h"

class UTextBlock;

/**
 * Intermission screen: winner line (live from GameState), Rematch (host only,
 * skips the countdown), Main Menu, Quit. The canvas scoreboard stays visible
 * behind it; the match still auto-restarts if nobody clicks.
 */
UCLASS()
class ARENAUI_API UArenaEndGameWidget : public UArenaPanelWidget
{
	GENERATED_BODY()

public:
	UArenaEndGameWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void BuildPanel(UVerticalBox* Column) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void OnRematch();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WinnerText;
};
