// ArenaFramework

#include "Menu/ArenaPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Menu/ArenaGameHUD.h"
#include "Menu/ArenaSettingsWidget.h"
#include "Kismet/KismetSystemLibrary.h"

TSharedRef<SWidget> UArenaPanelWidget::RebuildWidget()
{
	SetIsFocusable(true);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildPanel(ConstructRootColumn());
	}
	return Super::RebuildWidget();
}

UVerticalBox* UArenaPanelWidget::ConstructRootColumn()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	if (bDimBackground)
	{
		UBorder* Dim = WidgetTree->ConstructWidget<UBorder>();
		Dim->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));
		UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(Dim);
		DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		DimSlot->SetOffsets(FMargin(0.0f));
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	if (bFramePanel)
	{
		UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		UCanvasPanelSlot* FitSlot = Root->AddChildToCanvas(Fit);
		FitSlot->SetAnchors(FAnchors(0, 0, 1, 1));
		FitSlot->SetOffsets(FMargin(24));
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
		Width->SetWidthOverride(PanelWidth);
		Fit->AddChild(Width);
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
		Frame->SetBrushColor(FLinearColor(0.012f, 0.02f, 0.035f, 1.0f));
		Frame->SetPadding(FMargin(32));
		Frame->AddChild(Column);
		Width->AddChild(Frame);
		return Column;
	}
	UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ColumnSlot->SetAutoSize(true);
	return Column;
}

void UArenaPanelWidget::StyleActionButton(UButton* Button, UTextBlock* Text, bool bCompact)
{
	Text->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	if (bFramePanel)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = 18;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.93f, 0.96f, 1.0f)));
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.TintColor = FSlateColor(FLinearColor(0.065f, 0.11f, 0.16f));
		Style.Hovered.TintColor = FSlateColor(FLinearColor(0.08f, 0.27f, 0.39f));
		Style.Pressed.TintColor = FSlateColor(FLinearColor(0.04f, 0.17f, 0.27f));
		Style.NormalPadding = bCompact ? FMargin(12, 6) : FMargin(16, 12);
		Style.PressedPadding = bCompact ? FMargin(12, 7, 12, 5) : FMargin(16, 13, 16, 11);
		Button->SetStyle(Style);
	}
}

UButton* UArenaPanelWidget::MakeButton(UVerticalBox* Parent, const FString& Label, FName Handler)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(Label));
	StyleActionButton(Button, Text);
	Button->AddChild(Text);

	FScriptDelegate Delegate;
	Delegate.BindUFunction(this, Handler);
	Button->OnClicked.Add(Delegate);

	UVerticalBoxSlot* BoxSlot = Parent->AddChildToVerticalBox(Button);
	BoxSlot->SetPadding(FMargin(0.0f, 4.0f));
	BoxSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UArenaPanelWidget::AddTitle(UVerticalBox* Parent, const FString& Text, int32 FontSize)
{
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
	Title->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Title->GetFont();
	Font.Size = FontSize;
	Title->SetFont(Font);
	UVerticalBoxSlot* TitleSlot = Parent->AddChildToVerticalBox(Title);
	TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 24.0f));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
}

void UArenaPanelWidget::ReturnToMainMenu()
{
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}

	if (PC->HasAuthority())
	{
		// Listen host: server-travels the whole session away (clients drop).
		UGameplayStatics::OpenLevel(this, TEXT("L_MainMenu"), true);
	}
	else
	{
		PC->ClientTravel(TEXT("/Game/Arena/Maps/L_MainMenu"), ETravelType::TRAVEL_Absolute);
	}
}

void UArenaPanelWidget::OpenSettings()
{
	if (UArenaSettingsWidget* Settings =
		CreateWidget<UArenaSettingsWidget>(GetOwningPlayer(), UArenaSettingsWidget::StaticClass()))
	{
		Settings->OwningPanel = this;
		Settings->OwningPanelVisibility = GetVisibility();
		SetVisibility(ESlateVisibility::Hidden);
		Settings->AddToViewport(30); // above the pause menu / end-game screen (10)
		Settings->SetKeyboardFocus();
		if (AArenaGameHUD* GameHUD = Cast<AArenaGameHUD>(GetOwningPlayer()->GetHUD()))
		{
			GameHUD->RegisterSettingsOverlay(Settings);
		}
	}
}

void UArenaPanelWidget::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
