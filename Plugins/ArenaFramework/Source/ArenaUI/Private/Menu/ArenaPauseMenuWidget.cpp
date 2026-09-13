// ArenaFramework

#include "Menu/ArenaPauseMenuWidget.h"

#include "Components/VerticalBox.h"
#include "Menu/ArenaGameHUD.h"
#include "Modes/ArenaTrainingGameMode.h"
#include "Engine/World.h"

UArenaPauseMenuWidget::UArenaPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bDimBackground = true;
	bFramePanel = true;
	SetIsFocusable(true);
}

void UArenaPauseMenuWidget::BuildPanel(UVerticalBox* Column)
{
	AddTitle(Column, TEXT("MENU"));
	MakeButton(Column, TEXT("Resume"), GET_FUNCTION_NAME_CHECKED(UArenaPauseMenuWidget, OnResume));
	if (GetWorld()->GetAuthGameMode<AArenaTrainingGameMode>())
	{
		MakeButton(Column, TEXT("Reset Training"), GET_FUNCTION_NAME_CHECKED(UArenaPauseMenuWidget, OnResetTraining));
	}
	MakeButton(Column, TEXT("Settings"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, OpenSettings));
	MakeButton(Column, TEXT("Main Menu"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, ReturnToMainMenu));
	MakeButton(Column, TEXT("Quit"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, QuitGame));
}

FReply UArenaPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::P)
	{
		OnResume();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UArenaPauseMenuWidget::OnResetTraining()
{
	if (GetWorld()->GetAuthGameMode<AArenaTrainingGameMode>()) AArenaTrainingGameMode::OpenTraining(this);
}

void UArenaPauseMenuWidget::OnResume()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AArenaGameHUD* HUD = Cast<AArenaGameHUD>(PC->GetHUD()))
		{
			HUD->ClosePauseMenu();
		}
	}
}
