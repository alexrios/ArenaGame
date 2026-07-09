// ArenaFramework

#include "Menu/ArenaPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Menu/ArenaGameHUD.h"
#include "Menu/ArenaSettingsWidget.h"
#include "Kismet/KismetSystemLibrary.h"

TSharedRef<SWidget> UArenaPanelWidget::RebuildWidget()
{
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
	UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ColumnSlot->SetAutoSize(true);
	return Column;
}

UButton* UArenaPanelWidget::MakeButton(UVerticalBox* Parent, const FString& Label, FName Handler)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(Label));
	Text->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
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
