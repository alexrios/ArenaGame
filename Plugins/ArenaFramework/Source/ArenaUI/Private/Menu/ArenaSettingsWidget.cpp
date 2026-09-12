// ArenaFramework

#include "Menu/ArenaSettingsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CheckBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "EnhancedInputSubsystems.h"
#include "Input/ArenaDefaultInputLayout.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerController.h"
#include "Settings/ArenaGameUserSettings.h"
#include "UserSettings/EnhancedInputUserSettings.h"

namespace
{
	void StyleSettingsText(UTextBlock* Text)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = 20;
		Text->SetFont(Font);
		Text->SetAutoWrapText(true);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.93f, 0.96f, 1.0f)));
	}

	constexpr float MinFov = 70.0f;
	constexpr float MaxFov = 130.0f;
	constexpr float MinSensitivity = 0.1f;
	constexpr float MaxSensitivity = 5.0f;
	constexpr float MinCrosshair = 0.0f;
	constexpr float MaxCrosshair = 9.0f; // T_Crosshair_A..J

	FText KeyDisplay(const FKey& Key)
	{
		return Key.IsValid() ? Key.GetDisplayName() : FText::FromString(TEXT("---"));
	}

	// The 11 OA bodies with a genuine distinct model (Tools/stage_oa_assets.py
	// PLAYER_MODELS) - "Grism"/"Hunter" are bot-only skin aliases (see
	// PLAN_OA_INTEGRATION.md), not selectable here.
	const TCHAR* PlayerModelKeys[] = {
		TEXT("sarge"), TEXT("angelyss"), TEXT("major"), TEXT("gargoyle"), TEXT("kyonshi"),
		TEXT("liz"), TEXT("neko"), TEXT("beret"), TEXT("assassin"), TEXT("smarine"), TEXT("sorceress"),
	};

	FString CapitalizeModel(const FString& Model)
	{
		FString S = Model.ToLower();
		if (!S.IsEmpty())
		{
			S[0] = FChar::ToUpper(S[0]);
		}
		return S;
	}
}

UArenaSettingsWidget::UArenaSettingsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bDimBackground = true;
	bFramePanel = true;
	PanelWidth = 760.0f;
	SetIsFocusable(true);
}

UEnhancedInputUserSettings* UArenaSettingsWidget::GetUserSettings() const
{
	const APlayerController* PC = GetOwningPlayer();
	if (const UEnhancedInputLocalPlayerSubsystem* Subsystem = PC
		? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer())
		: nullptr)
	{
		return Subsystem->GetUserSettings();
	}
	return nullptr;
}

void UArenaSettingsWidget::BuildPanel(UVerticalBox* Column)
{
	AddTitle(Column, TEXT("SETTINGS"));
	// The title and Back button remain reachable while the options scroll.
	USizeBox* BodySize = WidgetTree->ConstructWidget<USizeBox>();
	BodySize->SetHeightOverride(560);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->SetAlwaysShowScrollbar(true);
	// Let the settings widget receive wheel input while a binding is armed.
	Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::Never);
	Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
	BodySize->AddChild(Scroll);
	UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(BodySize);
	BodySlot->SetHorizontalAlignment(HAlign_Fill);
	BodySlot->SetPadding(FMargin(0, 0, 0, 16));
	UVerticalBox* Options = WidgetTree->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(Options);

	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const float Fov = Settings ? Settings->FieldOfView : UArenaGameUserSettings::DefaultFieldOfView;
	const float Sensitivity = Settings ? Settings->MouseSensitivity : UArenaGameUserSettings::DefaultMouseSensitivity;

	BuildSliderRow(Options, TEXT("Field of view"), MinFov, MaxFov, Fov,
		GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnFovChanged),
		MutableView(FovSlider), MutableView(FovValueText));
	FovValueText->SetText(FText::AsNumber(FMath::RoundToInt(Fov)));

	BuildSliderRow(Options, TEXT("Mouse sensitivity"), MinSensitivity, MaxSensitivity, Sensitivity,
		GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnSensitivityChanged),
		MutableView(SensitivitySlider), MutableView(SensitivityValueText));
	SensitivityValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), Sensitivity)));

	const int32 CrosshairIndex = Settings ? Settings->CrosshairIndex : 0;
	BuildSliderRow(Options, TEXT("Crosshair"), MinCrosshair, MaxCrosshair, static_cast<float>(CrosshairIndex),
		GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnCrosshairChanged),
		MutableView(CrosshairSlider), MutableView(CrosshairValueText));
	CrosshairSlider->SetStepSize(1.0f);
	CrosshairValueText->SetText(FText::FromString(FString::Printf(TEXT("%c"), TCHAR('A' + CrosshairIndex))));

	const float HudScale = Settings ? FMath::Clamp(Settings->HudScale, 0.8f, 1.3f) : 1.0f;
	BuildSliderRow(Options, TEXT("HUD size"), 0.8f, 1.3f, HudScale,
		GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnHudScaleChanged),
		MutableView(HudScaleSlider), MutableView(HudScaleValueText));
	HudScaleValueText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(HudScale * 100))));
	UHorizontalBox* MetricsRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	UTextBlock* MetricsLabel = WidgetTree->ConstructWidget<UTextBlock>();
	MetricsLabel->SetText(FText::FromString(TEXT("Movement speed readout")));
	StyleSettingsText(MetricsLabel);
	MetricsRow->AddChildToHorizontalBox(MetricsLabel)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	MovementMetricsBox = WidgetTree->ConstructWidget<UCheckBox>();
	MovementMetricsBox->SetIsChecked(Settings && Settings->bShowMovementMetrics);
	MovementMetricsBox->OnCheckStateChanged.AddDynamic(this, &UArenaSettingsWidget::OnMovementMetricsChanged);
	MetricsRow->AddChildToHorizontalBox(MovementMetricsBox)->SetPadding(FMargin(12, 0));
	Options->AddChildToVerticalBox(MetricsRow)->SetPadding(FMargin(0, 10, 0, 20));

	BuildGraphicsRows(Options);

	AddTitle(Options, TEXT("CHARACTER"), 22);
	BuildModelRow(Options);

	AddTitle(Options, TEXT("KEY BINDINGS"), 22);
	BuildBindingRows(Options);

	MakeButton(Column, TEXT("Reset to Defaults"), GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnResetDefaults));
	MakeButton(Column, TEXT("Back"), GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnBack));
}

void UArenaSettingsWidget::BuildSliderRow(UVerticalBox* Parent, const FString& Label, float Min, float Max,
	float Value, FName Handler, USlider*& OutSlider, UTextBlock*& OutValueText)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(Label));
	StyleSettingsText(Text);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Text);
	LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	OutSlider = WidgetTree->ConstructWidget<USlider>();
	OutSlider->SetMinValue(Min);
	OutSlider->SetMaxValue(Max);
	OutSlider->SetValue(Value);
	FScriptDelegate Delegate;
	Delegate.BindUFunction(this, Handler);
	OutSlider->OnValueChanged.Add(Delegate);
	UHorizontalBoxSlot* SliderSlot = Row->AddChildToHorizontalBox(OutSlider);
	SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SliderSlot->SetVerticalAlignment(VAlign_Center);

	OutValueText = WidgetTree->ConstructWidget<UTextBlock>();
	StyleSettingsText(OutValueText);
	OutValueText->SetAutoWrapText(false);
	USizeBox* ValueSize = WidgetTree->ConstructWidget<USizeBox>();
	ValueSize->SetWidthOverride(64);
	ValueSize->AddChild(OutValueText);
	UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueSize);
	ValueSlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
	ValueSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.0f, 3.0f));
	RowSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UArenaSettingsWidget::BuildModelRow(UVerticalBox* Parent)
{
	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const FString CurrentModel = Settings ? Settings->PlayerModel : TEXT("sarge");

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(TEXT("Model")));
	StyleSettingsText(Text);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Text);
	LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	ModelCombo = WidgetTree->ConstructWidget<UComboBoxString>();
	for (const TCHAR* Key : PlayerModelKeys)
	{
		ModelCombo->AddOption(CapitalizeModel(Key));
	}
	ModelCombo->SetSelectedOption(CapitalizeModel(CurrentModel));
	ModelCombo->OnSelectionChanged.AddDynamic(this, &UArenaSettingsWidget::OnModelChanged);
	UHorizontalBoxSlot* ComboSlot = Row->AddChildToHorizontalBox(ModelCombo);
	ComboSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ComboSlot->SetVerticalAlignment(VAlign_Center);

	PortraitImage = WidgetTree->ConstructWidget<UImage>();
	PortraitImage->SetDesiredSizeOverride(FVector2D(48.0f, 48.0f));
	UHorizontalBoxSlot* PortraitSlot = Row->AddChildToHorizontalBox(PortraitImage);
	PortraitSlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
	PortraitSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.0f, 3.0f));
	RowSlot->SetHorizontalAlignment(HAlign_Fill);

	RefreshPortraitPreview(CurrentModel);
}

void UArenaSettingsWidget::BuildBindingRows(UVerticalBox* Parent)
{
	UEnhancedInputUserSettings* UserSettings = GetUserSettings();
	if (!UserSettings)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(TEXT("Key rebinding unavailable (user settings disabled)")));
		Parent->AddChildToVerticalBox(Text);
		return;
	}

	// Register the default layout so the key profile has rows even before a
	// pawn ever spawned (main menu). Same mappable names as the character's
	// context, so this merges instead of duplicating.
	if (!RegisteredContext)
	{
		RegisteredContext = FArenaDefaultInputLayout::Build(this).Context;
		UserSettings->RegisterInputMappingContext(RegisteredContext);
	}

	const UEnhancedPlayerMappableKeyProfile* Profile = UserSettings->GetActiveKeyProfile();
	for (const FArenaBindingRow& BindingRow : FArenaDefaultInputLayout::BindingRows())
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = BindingRow.MappingName;
		Args.Slot = BindingRow.Slot;
		const FPlayerKeyMapping* Mapping = Profile ? Profile->FindKeyMapping(Args) : nullptr;

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(BindingRow.DisplayName));
		StyleSettingsText(Label);
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Label);
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		LabelSlot->SetPadding(FMargin(0, 0, 12, 0));

		UButton* Button = WidgetTree->ConstructWidget<UButton>();
		UTextBlock* KeyText = WidgetTree->ConstructWidget<UTextBlock>();
		KeyText->SetText(Mapping ? KeyDisplay(Mapping->GetCurrentKey()) : FText::FromString(TEXT("---")));
		StyleActionButton(Button, KeyText, true);
		KeyText->SetAutoWrapText(true);
		KeyText->SetJustification(ETextJustify::Center);
		UButtonSlot* KeySlot = CastChecked<UButtonSlot>(Button->AddChild(KeyText));
		KeySlot->SetHorizontalAlignment(HAlign_Fill);
		KeySlot->SetPadding(FMargin(10, 6));
		FScriptDelegate Delegate;
		Delegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnBindingClicked));
		Button->OnClicked.Add(Delegate);
		UHorizontalBoxSlot* ButtonSlot = Row->AddChildToHorizontalBox(Button);
		FSlateChildSize KeyWidth(ESlateSizeRule::Fill);
		KeyWidth.Value = 1.4f;
		ButtonSlot->SetSize(KeyWidth);
		ButtonSlot->SetVerticalAlignment(VAlign_Center);

		BindingLabels.Add(KeyText);
		BindingButtons.Add(Button);

		UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row);
		RowSlot->SetPadding(FMargin(0.0f, 2.0f));
		RowSlot->SetHorizontalAlignment(HAlign_Fill);
	}
}

void UArenaSettingsWidget::RefreshBindingLabels()
{
	UEnhancedInputUserSettings* UserSettings = GetUserSettings();
	const UEnhancedPlayerMappableKeyProfile* Profile = UserSettings ? UserSettings->GetActiveKeyProfile() : nullptr;
	if (!Profile)
	{
		return;
	}

	const TArray<FArenaBindingRow>& Rows = FArenaDefaultInputLayout::BindingRows();
	for (int32 Index = 0; Index < BindingLabels.Num() && Index < Rows.Num(); ++Index)
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Rows[Index].MappingName;
		Args.Slot = Rows[Index].Slot;
		if (const FPlayerKeyMapping* Mapping = Profile->FindKeyMapping(Args))
		{
			BindingLabels[Index]->SetText(KeyDisplay(Mapping->GetCurrentKey()));
		}
	}
}

void UArenaSettingsWidget::OnBindingClicked()
{
	// OnClicked carries no sender; a click means the cursor is over the button.
	for (int32 Index = 0; Index < BindingButtons.Num(); ++Index)
	{
		if (BindingButtons[Index]->IsHovered())
		{
			// Re-arming (or switching rows) while armed: restore the old label first.
			if (ArmedRow != INDEX_NONE)
			{
				RefreshBindingLabels();
			}
			ArmedRow = Index;
			BindingLabels[Index]->SetText(FText::FromString(TEXT("press a key...")));
			SetKeyboardFocus();
			return;
		}
	}
}

void UArenaSettingsWidget::CommitRebind(const FKey& NewKey)
{
	UEnhancedInputUserSettings* UserSettings = GetUserSettings();
	const TArray<FArenaBindingRow>& Rows = FArenaDefaultInputLayout::BindingRows();
	if (UserSettings && Rows.IsValidIndex(ArmedRow))
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Rows[ArmedRow].MappingName;
		Args.Slot = Rows[ArmedRow].Slot;
		Args.NewKey = NewKey;
		FGameplayTagContainer FailureReason;
		UserSettings->MapPlayerKey(Args, FailureReason);
		UserSettings->ApplySettings();

		// Rebuild live mappings so the new key works immediately in-match.
		if (const APlayerController* PC = GetOwningPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				Subsystem->RequestRebuildControlMappings();
			}
		}
	}
	ArmedRow = INDEX_NONE;
	RefreshBindingLabels();
}

FReply UArenaSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (ArmedRow != INDEX_NONE)
	{
		if (InKeyEvent.GetKey() == EKeys::Escape)
		{
			ArmedRow = INDEX_NONE;
			RefreshBindingLabels();
		}
		else
		{
			CommitRebind(InKeyEvent.GetKey());
		}
		return FReply::Handled();
	}
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnBack();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UArenaSettingsWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (ArmedRow != INDEX_NONE)
	{
		// Only a click ON the armed row's own button is a rebind attempt - a
		// click anywhere else (Back, Reset, a different binding row) must not
		// silently rebind to that mouse button instead of activating it.
		// Cancel the same as Escape and let the click fall through to whatever
		// it actually landed on.
		if (BindingButtons.IsValidIndex(ArmedRow) && BindingButtons[ArmedRow]->IsHovered())
		{
			CommitRebind(InMouseEvent.GetEffectingButton());
			return FReply::Handled();
		}
		ArmedRow = INDEX_NONE;
		RefreshBindingLabels();
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UArenaSettingsWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (ArmedRow != INDEX_NONE)
	{
		CommitRebind(InMouseEvent.GetWheelDelta() > 0.0f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown);
		return FReply::Handled();
	}
	return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
}

void UArenaSettingsWidget::OnFovChanged(float Value)
{
	const float Fov = FMath::RoundToFloat(Value);
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		Settings->FieldOfView = Fov;
	}
	FovValueText->SetText(FText::AsNumber(FMath::RoundToInt(Fov)));
	ApplyToPawn();
}

void UArenaSettingsWidget::OnSensitivityChanged(float Value)
{
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		Settings->MouseSensitivity = Value;
	}
	SensitivityValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), Value)));
}

void UArenaSettingsWidget::OnCrosshairChanged(float Value)
{
	const int32 Index = FMath::RoundToInt(Value);
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		Settings->CrosshairIndex = Index;
	}
	CrosshairValueText->SetText(FText::FromString(FString::Printf(TEXT("%c"), TCHAR('A' + Index))));
}

void UArenaSettingsWidget::OnHudScaleChanged(float Value)
{
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get()) Settings->HudScale = Value;
	HudScaleValueText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value * 100))));
}

void UArenaSettingsWidget::OnMovementMetricsChanged(bool bChecked)
{
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get()) Settings->bShowMovementMetrics = bChecked;
}

void UArenaSettingsWidget::OnModelChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	ApplySelectedModel(SelectedItem.ToLower());
}

void UArenaSettingsWidget::ApplySelectedModel(const FString& ModelKey)
{
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		Settings->PlayerModel = ModelKey;
	}
	RefreshPortraitPreview(ModelKey);

	// Live round-trip if a pawn is already possessed (mid-match preview) -
	// AArenaCharacter::RefreshCharacterModel is bound to the PlayerState's
	// OnCharacterInfoChanged delegate and reskins immediately, no respawn needed.
	if (AArenaPlayerController* PC = Cast<AArenaPlayerController>(GetOwningPlayer()))
	{
		PC->ServerSetCharacterModel(FName(*ModelKey));
	}
}

void UArenaSettingsWidget::RefreshPortraitPreview(const FString& ModelKey)
{
	if (!PortraitImage)
	{
		return;
	}
	const FString Name = FString::Printf(TEXT("T_Portrait_%s"), *CapitalizeModel(ModelKey));
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/UI/Portraits/%s.%s"), *Name, *Name);
	UTexture2D* Portrait = Cast<UTexture2D>(FSoftObjectPath(Path).TryLoad());
	// Clear the previous model's portrait when an optional asset is missing.
	PortraitImage->SetBrushFromTexture(Portrait);
	PortraitImage->SetColorAndOpacity(Portrait ? FLinearColor::White : FLinearColor::Transparent);
}

void UArenaSettingsWidget::ApplyToPawn()
{
	if (AArenaPlayerController* PC = Cast<AArenaPlayerController>(GetOwningPlayer())) PC->ApplyAudioSettings();
	if (AArenaCharacter* Character = Cast<AArenaCharacter>(GetOwningPlayerPawn()))
	{
		Character->ApplyUserSettings();
	}
}

void UArenaSettingsWidget::OnResetDefaults()
{
	if (DisplayConfirmDeadline > 0) OnRevertDisplay();
	if (UEnhancedInputUserSettings* UserSettings = GetUserSettings())
	{
		FGameplayTagContainer FailureReason;
		UserSettings->ResetKeyProfileIdToDefault(UserSettings->GetActiveKeyProfileId(), FailureReason);
		UserSettings->ApplySettings();
	}
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		Settings->FieldOfView = UArenaGameUserSettings::DefaultFieldOfView;
		Settings->MouseSensitivity = UArenaGameUserSettings::DefaultMouseSensitivity;
		FovSlider->SetValue(Settings->FieldOfView);
		FovValueText->SetText(FText::AsNumber(FMath::RoundToInt(Settings->FieldOfView)));
		SensitivitySlider->SetValue(Settings->MouseSensitivity);
		SensitivityValueText->SetText(FText::FromString(
			FString::Printf(TEXT("%.2f"), Settings->MouseSensitivity)));
		Settings->HudScale = 1.0f;
		Settings->bShowMovementMetrics = false;
		HudScaleSlider->SetValue(1.0f);
		HudScaleValueText->SetText(FText::FromString(TEXT("100%")));
		MovementMetricsBox->SetIsChecked(false);
		Settings->SetArenaGraphicsPreset(1);
		Settings->SetFrameRateLimit(120);
		Settings->SetVSyncEnabled(false);
		Settings->WeaponMotionScale = 0.65f;
		Settings->MusicVolume = 0.25f;
		Settings->JumpBufferMilliseconds = 0;
		Settings->bShowFrameStats = false;
		Settings->ApplyNonResolutionSettings();
		RefreshGraphicsControls();
		Settings->CrosshairIndex = 0;
		CrosshairSlider->SetValue(0.0f);
		CrosshairValueText->SetText(FText::FromString(TEXT("A")));
	}
	if (ModelCombo)
	{
		ModelCombo->SetSelectedOption(CapitalizeModel(PlayerModelKeys[0]));
	}
	ApplySelectedModel(PlayerModelKeys[0]);
	ArmedRow = INDEX_NONE;
	RefreshBindingLabels();
	ApplyToPawn();
}

void UArenaSettingsWidget::SaveAll()
{
	if (UEnhancedInputUserSettings* UserSettings = GetUserSettings())
	{
		UserSettings->SaveSettings();
	}
	if (UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get())
	{
		Settings->SaveSettings();
	}
}

void UArenaSettingsWidget::OnBack()
{
	SaveAll();
	RemoveFromParent();
}

void UArenaSettingsWidget::NativeDestruct()
{
	if (DisplayConfirmDeadline > 0) OnRevertDisplay();
	SaveAll();

	// A fresh widget is constructed every time Settings is opened, so without this
	// each open registers another distinct-but-redundant IMC into the player's
	// long-lived UEnhancedInputUserSettings, leaking one object per open for the
	// rest of the session. Unregistering here only removes it from that
	// bookkeeping set - it does not touch the profile's saved key mappings.
	if (RegisteredContext)
	{
		if (UEnhancedInputUserSettings* UserSettings = GetUserSettings())
		{
			UserSettings->UnregisterInputMappingContext(RegisteredContext);
		}
		RegisteredContext = nullptr;
	}

	// RemoveFromParent() alone leaves Slate's keyboard focus target dangling -
	// nothing else claims it until the player clicks something. Hand it back to
	// whichever panel (main menu / pause menu) opened this overlay.
	if (UUserWidget* Owner = OwningPanel.Get())
	{
		Owner->SetVisibility(OwningPanelVisibility);
		Owner->SetKeyboardFocus();
	}

	Super::NativeDestruct();
}
