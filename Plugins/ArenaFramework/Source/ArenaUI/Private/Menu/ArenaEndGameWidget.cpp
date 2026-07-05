// ArenaFramework

#include "Menu/ArenaEndGameWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Modes/ArenaGameMode.h"
#include "Modes/ArenaGameState.h"

UArenaEndGameWidget::UArenaEndGameWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bDimBackground = false; // keep the canvas scoreboard readable behind it
	SetIsFocusable(true);
}

void UArenaEndGameWidget::BuildPanel(UVerticalBox* Column)
{
	WinnerText = WidgetTree->ConstructWidget<UTextBlock>();
	WinnerText->SetText(FText::FromString(TEXT("MATCH OVER")));
	WinnerText->SetColorAndOpacity(FSlateColor(FLinearColor::Yellow));
	FSlateFontInfo Font = WinnerText->GetFont();
	Font.Size = 36;
	WinnerText->SetFont(Font);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(WinnerText);
	TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 24.0f));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	if (GetWorld() && GetWorld()->GetAuthGameMode<AArenaGameMode>())
	{
		MakeButton(Column, TEXT("Rematch"), GET_FUNCTION_NAME_CHECKED(UArenaEndGameWidget, OnRematch));
	}
	MakeButton(Column, TEXT("Main Menu"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, ReturnToMainMenu));
	MakeButton(Column, TEXT("Quit"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, QuitGame));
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
