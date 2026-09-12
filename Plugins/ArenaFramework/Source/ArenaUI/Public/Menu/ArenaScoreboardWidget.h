// ArenaFramework
#pragma once

#include "Blueprint/UserWidget.h"
#include "Menu/ArenaPanelWidget.h"
#include "ArenaScoreboardWidget.generated.h"

class UScrollBox;
class UVerticalBox;
class UTexture2D;

/** Shared standings table for the held scoreboard and the intermission panel. */
UCLASS()
class ARENAUI_API UArenaScoreboardWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void ScrollRows(float Direction);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	void RefreshRows();
	UTexture2D* Portrait(FName Model, uint8 Team);
	UPROPERTY(Transient) TObjectPtr<UScrollBox> Scroll;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UTexture2D>> Portraits;
	FString LastSnapshot;
	float RefreshIn = 0.0f;
};

UCLASS()
class ARENAUI_API UArenaScoreboardPanelWidget : public UArenaPanelWidget
{
	GENERATED_BODY()
public:
	UArenaScoreboardPanelWidget(const FObjectInitializer& Initializer);
	void ScrollRows(float Direction);
protected:
	virtual void BuildPanel(UVerticalBox* Column) override;
	UPROPERTY(Transient) TObjectPtr<UArenaScoreboardWidget> Table;
};
