// ArenaFramework

#include "Menu/ArenaEndGameWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Menu/ArenaScoreboardWidget.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Modes/ArenaGameMode.h"
#include "Modes/ArenaGameState.h"

UArenaEndGameWidget::UArenaEndGameWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bDimBackground = true;
	bFramePanel = true;
	PanelWidth = 880.0f;
	SetIsFocusable(true);
}

void UArenaEndGameWidget::BuildPanel(UVerticalBox* Column)
{
	WinnerText = WidgetTree->ConstructWidget<UTextBlock>();
	WinnerText->SetText(FText::FromString(TEXT("MATCH OVER")));
	WinnerText->SetColorAndOpacity(FSlateColor(FLinearColor::Yellow));
	FSlateFontInfo Font = WinnerText->GetFont();
	Font.Size = 28;
	WinnerText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	WinnerText->SetJustification(ETextJustify::Center);
	WinnerText->SetFont(Font);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(WinnerText);
	TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 24.0f));
	TitleSlot->SetHorizontalAlignment(HAlign_Fill);

	UArenaScoreboardWidget* Table = WidgetTree->ConstructWidget<UArenaScoreboardWidget>();
	Table->SetOwningPlayer(GetOwningPlayer());
	Column->AddChildToVerticalBox(Table);
	UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
	Column->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0, 20, 0, 0));
	const auto AddAction = [this, Actions](const TCHAR* Label, FName Handler)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>();
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(Label));
		StyleActionButton(Button, Text, true);
		Button->AddChild(Text);
		FScriptDelegate Delegate;
		Delegate.BindUFunction(this, Handler);
		Button->OnClicked.Add(Delegate);
		UHorizontalBoxSlot* Slot = Actions->AddChildToHorizontalBox(Button);
		Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Slot->SetPadding(FMargin(4, 0));
	};
	if (GetWorld() && GetWorld()->GetAuthGameMode<AArenaGameMode>())
		AddAction(TEXT("Rematch"), GET_FUNCTION_NAME_CHECKED(UArenaEndGameWidget, OnRematch));
	AddAction(TEXT("Main Menu"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, ReturnToMainMenu));
	AddAction(TEXT("Quit"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, QuitGame));
}

void UArenaEndGameWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// WinnerName may replicate after the match-state flip; refresh live.
	if (WinnerText)
	{
		if (const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
			GS && !GS->WinnerName.IsEmpty())
		{
			WinnerText->SetText(FText::FromString(FString::Printf(TEXT("%s WINS"), *GS->WinnerName.ToUpper())));
		}
	}
}

void UArenaEndGameWidget::OnRematch()
{
	if (AArenaGameMode* GameMode = GetWorld()->GetAuthGameMode<AArenaGameMode>())
	{
		GameMode->RequestImmediateRestart();
	}
}
