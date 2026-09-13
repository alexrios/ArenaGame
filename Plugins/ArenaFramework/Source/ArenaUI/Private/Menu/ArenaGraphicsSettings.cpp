// ArenaFramework
#include "Menu/ArenaSettingsWidget.h"
#include "Settings/ArenaGameUserSettings.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"

void UArenaSettingsWidget::BuildGraphicsRows(UVerticalBox* Parent)
{
    AddTitle(Parent, TEXT("VIDEO & COMFORT"), 22);
    auto Row = [&](const TCHAR* Label) -> UHorizontalBox*
    {
        UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
        UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
        Text->SetText(FText::FromString(Label));
        Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
        Line->AddChildToHorizontalBox(Text)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Parent->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 5));
        return Line;
    };
    auto Combo = [&](const TCHAR* Label, const TArray<FString>& Values) -> UComboBoxString*
    {
        UHorizontalBox* Line = Row(Label);
        UComboBoxString* Box = WidgetTree->ConstructWidget<UComboBoxString>();
        for (const FString& Value : Values) Box->AddOption(Value);
        Line->AddChildToHorizontalBox(Box)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        return Box;
    };
    auto Check = [&](const TCHAR* Label) -> UCheckBox*
    {
        UCheckBox* Box = WidgetTree->ConstructWidget<UCheckBox>();
        Row(Label)->AddChildToHorizontalBox(Box);
        return Box;
    };
    auto Slider = [&](const TCHAR* Label, float Min, float Max, TObjectPtr<UTextBlock>& ValueText) -> USlider*
    {
        USlider* Control = WidgetTree->ConstructWidget<USlider>();
        Control->SetMinValue(Min); Control->SetMaxValue(Max); Control->SetStepSize(0.01f);
        UHorizontalBox* Line = Row(Label);
        Line->AddChildToHorizontalBox(Control)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ValueText = WidgetTree->ConstructWidget<UTextBlock>();
        ValueText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 16));
        Line->AddChildToHorizontalBox(ValueText)->SetPadding(FMargin(8,0,0,0));
        Control->OnValueChanged.AddDynamic(this, &UArenaSettingsWidget::OnComfortValueChanged);
        return Control;
    };
    GraphicsCombo = Combo(TEXT("Quality preset"), {TEXT("Competitive"), TEXT("Balanced"), TEXT("Quality (Lumen)")});
    GraphicsCombo->SetToolTipText(FText::FromString(TEXT("Competitive prioritizes frame rate. Balanced improves edge stability. Quality adds indirect lighting, reflections and more detailed, naturally softened shadows on supported hardware.")));
    TArray<FIntPoint> Supported;
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
    Supported.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });
    TArray<FString> Resolutions;
    for (FIntPoint Size : Supported)
        if (Size.X >= 640 && Size.Y >= 480) Resolutions.AddUnique(FString::Printf(TEXT("%d x %d"), Size.X, Size.Y));
    ResolutionCombo = Combo(TEXT("Display resolution"), Resolutions);
    WindowCombo = Combo(TEXT("Display mode"), {TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Windowed")});
    FpsCombo = Combo(TEXT("Frame limit"), {TEXT("60"), TEXT("120"), TEXT("144"), TEXT("165"), TEXT("240"), TEXT("360"), TEXT("Unlimited")});
    AACombo = Combo(TEXT("Anti-aliasing"), {TEXT("FXAA"), TEXT("TAA"), TEXT("TSR")});
    ResolutionScaleSlider = Slider(TEXT("Render scale"), 50, 100, RenderValue);
    VSyncBox = Check(TEXT("VSync"));
    BlurBox = Check(TEXT("Motion blur"));
    FrameStatsBox = Check(TEXT("FPS / frame time"));
    WeaponMotionSlider = Slider(TEXT("Weapon motion"), 0, 1, MotionValue);
    MusicVolumeSlider = Slider(TEXT("Music volume"), 0, 1, MusicValue);
    JumpBufferCombo = Combo(TEXT("Jump input buffer"), {TEXT("Off (classic)"), TEXT("50 ms"), TEXT("80 ms"), TEXT("100 ms")});
    DisplayStatus = WidgetTree->ConstructWidget<UTextBlock>();
    DisplayStatus->SetAutoWrapText(true);
    DisplayStatus->SetText(FText::FromString(TEXT("Apply to preview. Display changes revert after 15 seconds unless kept.")));
    Parent->AddChildToVerticalBox(DisplayStatus)->SetPadding(FMargin(0, 10));
    ApplyGraphicsButton = MakeButton(Parent, TEXT("Apply video & comfort"), GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnApplyGraphics));
    KeepDisplayButton = MakeButton(Parent, TEXT("Keep display settings"), GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnKeepDisplay));
    RevertDisplayButton = MakeButton(Parent, TEXT("Revert display settings"), GET_FUNCTION_NAME_CHECKED(UArenaSettingsWidget, OnRevertDisplay));
    KeepDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
    RevertDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
    RefreshGraphicsControls();
    OnComfortValueChanged(0);
    GraphicsCombo->OnSelectionChanged.AddDynamic(this, &UArenaSettingsWidget::OnGraphicsPresetChanged);
}

void UArenaSettingsWidget::RefreshGraphicsControls()
{
    const UArenaGameUserSettings* S = UArenaGameUserSettings::Get();
    if (!S || !GraphicsCombo) return;
    GraphicsCombo->SetSelectedIndex(S->GraphicsPreset);
    const FIntPoint Size = S->GetScreenResolution();
    const FString Res = FString::Printf(TEXT("%d x %d"), Size.X, Size.Y);
    if (ResolutionCombo->FindOptionIndex(Res) == INDEX_NONE) ResolutionCombo->AddOption(Res);
    ResolutionCombo->SetSelectedOption(Res);
    WindowCombo->SetSelectedIndex(static_cast<int32>(S->GetFullscreenMode()));
    const FString Fps = S->GetFrameRateLimit() > 0 ? FString::FromInt(FMath::RoundToInt(S->GetFrameRateLimit())) : TEXT("Unlimited");
    if (FpsCombo->FindOptionIndex(Fps) == INDEX_NONE) FpsCombo->AddOption(Fps);
    FpsCombo->SetSelectedOption(Fps);
    AACombo->SetSelectedIndex(S->AntiAliasingMethod == 1 ? 0 : S->AntiAliasingMethod == 2 ? 1 : 2);
    float Normalized, Scale, MinScale, MaxScale;
    S->GetResolutionScaleInformationEx(Normalized, Scale, MinScale, MaxScale);
    ResolutionScaleSlider->SetValue(Scale);
    VSyncBox->SetIsChecked(S->IsVSyncEnabled());
    BlurBox->SetIsChecked(S->bMotionBlur);
    FrameStatsBox->SetIsChecked(S->bShowFrameStats);
    WeaponMotionSlider->SetValue(S->WeaponMotionScale);
    MusicVolumeSlider->SetValue(S->MusicVolume);
    JumpBufferCombo->SetSelectedIndex(S->JumpBufferMilliseconds >= 100 ? 3 : S->JumpBufferMilliseconds >= 80 ? 2 : S->JumpBufferMilliseconds > 0 ? 1 : 0);
    OnComfortValueChanged(0);
}

void UArenaSettingsWidget::OnGraphicsPresetChanged(FString Item, ESelectInfo::Type Type)
{
    if (Type != ESelectInfo::Direct && AACombo) AACombo->SetSelectedIndex(GraphicsCombo->GetSelectedIndex() == 0 ? 1 : 2);
}

void UArenaSettingsWidget::OnApplyGraphics()
{
    UArenaGameUserSettings* S = UArenaGameUserSettings::Get();
    if (!S) return;
    if (DisplayConfirmDeadline > 0) return;
    PreviousResolution = S->GetScreenResolution();
    PreviousWindowMode = static_cast<int32>(S->GetFullscreenMode());
    FString Width, Height;
    if (ResolutionCombo->GetSelectedOption().Split(TEXT(" x "), &Width, &Height))
    {
        const FIntPoint Size(FCString::Atoi(*Width), FCString::Atoi(*Height));
        if (Size.X >= 640 && Size.Y >= 480) S->SetScreenResolution(Size);
    }
    S->SetFullscreenMode(static_cast<EWindowMode::Type>(FMath::Clamp(WindowCombo->GetSelectedIndex(), 0, 2)));
    S->SetArenaGraphicsPreset(GraphicsCombo->GetSelectedIndex());
    S->SetFrameRateLimit(FpsCombo->GetSelectedOption() == TEXT("Unlimited") ? 0 : FCString::Atof(*FpsCombo->GetSelectedOption()));
    const int32 AA[] = {1, 2, 4};
    S->AntiAliasingMethod = AA[FMath::Clamp(AACombo->GetSelectedIndex(), 0, 2)];
    S->SetResolutionScaleValueEx(ResolutionScaleSlider->GetValue());
    S->SetVSyncEnabled(VSyncBox->IsChecked());
    S->bMotionBlur = BlurBox->IsChecked();
    S->bShowFrameStats = FrameStatsBox->IsChecked();
    S->WeaponMotionScale = WeaponMotionSlider->GetValue();
    S->MusicVolume = MusicVolumeSlider->GetValue();
    const int32 Buffers[] = {0, 50, 80, 100};
    S->JumpBufferMilliseconds = Buffers[FMath::Clamp(JumpBufferCombo->GetSelectedIndex(), 0, 3)];
    S->bVideoModePending = PreviousResolution != S->GetScreenResolution() || PreviousWindowMode != static_cast<int32>(S->GetFullscreenMode());
    S->ApplySettings(false);
    ApplyToPawn();
    if (PreviousResolution != S->GetScreenResolution() || PreviousWindowMode != static_cast<int32>(S->GetFullscreenMode()))
    {
        ApplyGraphicsButton->SetIsEnabled(false);
        DisplayConfirmDeadline = FPlatformTime::Seconds() + 15.0;
        KeepDisplayButton->SetVisibility(ESlateVisibility::Visible);
        RevertDisplayButton->SetVisibility(ESlateVisibility::Visible);
    }
    else OnKeepDisplay();
}

void UArenaSettingsWidget::OnKeepDisplay()
{
    if (UArenaGameUserSettings* S = UArenaGameUserSettings::Get()) { S->bVideoModePending=false; S->ConfirmVideoMode(); S->SaveSettings(); }
    ApplyGraphicsButton->SetIsEnabled(true);
    DisplayConfirmDeadline = 0;
    KeepDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
    RevertDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
    DisplayStatus->SetText(FText::FromString(TEXT("Settings applied.")));
}

void UArenaSettingsWidget::OnRevertDisplay()
{
    if (DisplayConfirmDeadline <= 0) return;
    ApplyGraphicsButton->SetIsEnabled(true);
    if (UArenaGameUserSettings* S = UArenaGameUserSettings::Get())
    {
        S->bVideoModePending=false;
        S->SetScreenResolution(PreviousResolution);
        S->SetFullscreenMode(static_cast<EWindowMode::Type>(PreviousWindowMode));
        S->ApplyResolutionSettings(false); S->ConfirmVideoMode(); S->SaveSettings();
    }
    DisplayConfirmDeadline = 0;
    KeepDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
    RevertDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
    DisplayStatus->SetText(FText::FromString(TEXT("Previous display settings restored.")));
    RefreshGraphicsControls();
    OnComfortValueChanged(0);
}

void UArenaSettingsWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (DisplayConfirmDeadline <= 0) return;
    const int32 Seconds = FMath::CeilToInt(DisplayConfirmDeadline - FPlatformTime::Seconds());
    if (Seconds <= 0) OnRevertDisplay();
    else DisplayStatus->SetText(FText::FromString(FString::Printf(TEXT("Keep this display mode? Reverting in %d seconds."), Seconds)));
}

void UArenaSettingsWidget::OnComfortValueChanged(float)
{
 if (RenderValue && ResolutionScaleSlider) RenderValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),ResolutionScaleSlider->GetValue())));
 if (MotionValue && WeaponMotionSlider) MotionValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),WeaponMotionSlider->GetValue()*100)));
 if (MusicValue && MusicVolumeSlider) MusicValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),MusicVolumeSlider->GetValue()*100)));
}
