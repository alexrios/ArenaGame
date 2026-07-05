// ArenaFramework

#pragma once

#include "Menu/ArenaPanelWidget.h"
#include "ArenaSettingsWidget.generated.h"

class UEnhancedInputUserSettings;
class UInputMappingContext;
class USlider;
class UTextBlock;

/**
 * Settings overlay (opened from the main menu or the pause menu): FOV and
 * mouse sensitivity sliders (UArenaGameUserSettings, GameUserSettings.ini)
 * plus key rebinding through EnhancedInputUserSettings. Rebinds arm on click
 * and capture the next key/mouse press (Escape cancels).
 */
UCLASS()
class ARENAUI_API UArenaSettingsWidget : public UArenaPanelWidget
{
	GENERATED_BODY()

public:
	UArenaSettingsWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void BuildPanel(UVerticalBox* Column) override;
	virtual void NativeDestruct() override;

	// Key capture while a rebind is armed (preview: runs before child buttons).
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UFUNCTION() void OnFovChanged(float Value);
	UFUNCTION() void OnSensitivityChanged(float Value);
	UFUNCTION() void OnCrosshairChanged(float Value);
	UFUNCTION() void OnBindingClicked();
	UFUNCTION() void OnResetDefaults();
	UFUNCTION() void OnBack();

private:
	// The user-settings store for the owning local player (null if disabled).
	UEnhancedInputUserSettings* GetUserSettings() const;

	void BuildSliderRow(UVerticalBox* Parent, const FString& Label, float Min, float Max,
		float Value, FName Handler, USlider*& OutSlider, UTextBlock*& OutValueText);
	void BuildBindingRows(UVerticalBox* Parent);
	void RefreshBindingLabels();
	void CommitRebind(const FKey& NewKey);
	void SaveAll();

	// Applies the FOV live to the possessed pawn (no-op in the main menu).
	void ApplyToPawn();

	// Layout registered so the profile has rows even with no pawn (main menu).
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> RegisteredContext;

	UPROPERTY(Transient) TObjectPtr<USlider> FovSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FovValueText;
	UPROPERTY(Transient) TObjectPtr<USlider> SensitivitySlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SensitivityValueText;
	UPROPERTY(Transient) TObjectPtr<USlider> CrosshairSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CrosshairValueText;

	// Per FArenaDefaultInputLayout::BindingRows() index: the label inside that
	// row's rebind button, and the button itself (UButton::OnClicked carries no
	// payload, so clicks are resolved by scanning the buttons).
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> BindingLabels;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> BindingButtons;

	// BindingRows() index currently armed for rebind; INDEX_NONE when idle.
	int32 ArmedRow = INDEX_NONE;
};
