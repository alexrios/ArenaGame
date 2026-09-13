// ArenaFramework

#pragma once

#include "Menu/ArenaPanelWidget.h"
#include "Types/SlateEnums.h"
#include "ArenaMainMenuWidget.generated.h"

class UComboBoxString;
class UEditableTextBox;
class UVerticalBox;
class UWidgetSwitcher;

/**
 * Front end, built entirely in C++ (no widget Blueprint assets). Two pages on
 * a switcher: the main page (Play / Training Center / Join by IP / Quit) and the create-game
 * page (mode, map, bots, skill, limits, warmup -> host a listen server).
 */
UCLASS()
class ARENAUI_API UArenaMainMenuWidget : public UArenaPanelWidget
{
	GENERATED_BODY()

public:
	UArenaMainMenuWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual void BuildPanel(UVerticalBox* Column) override;

	void BuildMainPage(UVerticalBox* Page);
	void BuildCreatePage(UVerticalBox* Page);

	// Label + control on one line of the create-game form.
	void MakeRow(UVerticalBox* Parent, const FString& Label, UWidget* Control);
	UComboBoxString* MakeCombo(const TArray<FString>& Options, const FString& Default);

	UFUNCTION() void OnPlay();
	UFUNCTION() void OnTraining();
	UFUNCTION() void OnBack();
	UFUNCTION() void OnStart();
	UFUNCTION() void OnJoin();
	UFUNCTION() void OnModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Switcher;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> IpBox;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> ModeCombo;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> MapCombo;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> BotsCombo;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> SkillCombo;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> ScoreLimitBox;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> TimeLimitBox;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> WarmupBox;

	// Display name (combo entry, e.g. "aggressor") -> full level asset path
	// (e.g. "/Game/Arena/Maps/OA/aggressor"), in combo display order. Every
	// entry goes through this so OnStart() never has to special-case
	// hand-built vs OA maps.
	TArray<TPair<FString, FString>> MapPathsByDisplayName;
	void AddMapOption(const FString& DisplayName, const FString& LevelPath);
};
