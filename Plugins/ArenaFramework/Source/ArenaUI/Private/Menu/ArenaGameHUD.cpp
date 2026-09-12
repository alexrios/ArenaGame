// ArenaFramework

#include "Menu/ArenaGameHUD.h"

#include "Blueprint/UserWidget.h"
#include "Components/InputComponent.h"
#include "GameFramework/GameMode.h"
#include "Menu/ArenaEndGameWidget.h"
#include "Menu/ArenaScoreboardWidget.h"
#include "Menu/ArenaPauseMenuWidget.h"
#include "Modes/ArenaGameState.h"

AArenaGameHUD::AArenaGameHUD()
{
	bUseCanvasResults = false; // the UMG end-game screen owns the winner line
}

void AArenaGameHUD::BeginPlay()
{
	Super::BeginPlay();

	// AArenaMenuHUD::BeginPlay leaves the PlayerController's input mode at
	// UIOnly for the main menu, and that mode persists across the travel into
	// a match (it lives on the viewport/local player, not the PC instance) -
	// nothing else ever resets it to GameOnly when a match actually starts, so
	// without this WASD/mouse silently never reach the character at all.
	SetMenuInput(false, nullptr);
}

void AArenaGameHUD::DrawHUD()
{
	EnsureInputBound();
	UpdateEndGameScreen();
	UpdateScoreboard();
	Super::DrawHUD();
}

void AArenaGameHUD::EnsureInputBound()
{
	APlayerController* PC = GetOwningPlayerController();
	if (bInputBound || !PC || !PC->InputComponent)
	{
		return;
	}
	PC->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AArenaGameHUD::TogglePauseMenu);
	PC->InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AArenaGameHUD::TogglePauseMenu);
	PC->InputComponent->BindKey(EKeys::PageUp, IE_Pressed, this, &AArenaGameHUD::ScoreboardPageUp);
	PC->InputComponent->BindKey(EKeys::PageDown, IE_Pressed, this, &AArenaGameHUD::ScoreboardPageDown);
	bInputBound = true;
}

void AArenaGameHUD::TogglePauseMenu()
{
	if (EndGameScreen)
	{
		return; // intermission owns the screen
	}
	if (PauseMenu)
	{
		ClosePauseMenu();
		return;
	}

	PauseMenu = CreateWidget<UArenaPauseMenuWidget>(GetOwningPlayerController(),
		UArenaPauseMenuWidget::StaticClass());
	if (PauseMenu)
	{
		PauseMenu->AddToViewport(10);
		SetMenuInput(true, PauseMenu);
	}
}

void AArenaGameHUD::ClosePauseMenu()
{
	if (PauseMenu)
	{
		PauseMenu->RemoveFromParent();
		PauseMenu = nullptr;
		SetMenuInput(false, nullptr);
	}
}

void AArenaGameHUD::RegisterSettingsOverlay(UUserWidget* Settings)
{
	ActiveSettings = Settings;
}

void AArenaGameHUD::UpdateEndGameScreen()
{
	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	const bool bPostMatch = GS && GS->GetMatchState() == MatchState::WaitingPostMatch;

	if (bPostMatch && !EndGameScreen)
	{
		ClosePauseMenu();
		if (ActiveSettings)
		{
			// Settings can be open above the pause menu when the match ends -
			// without this it's left rendering, cut off from keyboard focus,
			// on top of the freshly-created EndGameScreen underneath it.
			ActiveSettings->RemoveFromParent();
			ActiveSettings = nullptr;
		}
		EndGameScreen = CreateWidget<UArenaEndGameWidget>(GetOwningPlayerController(),
			UArenaEndGameWidget::StaticClass());
		if (EndGameScreen)
		{
			EndGameScreen->AddToViewport(10);
			SetMenuInput(true, EndGameScreen);
		}
	}
	else if (!bPostMatch && EndGameScreen)
	{
		// Rematch went live without a travel (Duel's soft restart).
		EndGameScreen->RemoveFromParent();
		EndGameScreen = nullptr;
		SetMenuInput(false, nullptr);
	}
}

void AArenaGameHUD::SetMenuInput(bool bMenuOpen, UUserWidget* Focus)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	PC->SetShowMouseCursor(bMenuOpen);
	if (bMenuOpen)
	{
		FInputModeUIOnly InputMode;
		if (Focus)
		{
			InputMode.SetWidgetToFocus(Focus->TakeWidget());
		}
		PC->SetInputMode(InputMode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void AArenaGameHUD::DrawScoreboard()
{
	// Both scoreboard presentations use UArenaScoreboardWidget, never a canvas copy.
}

void AArenaGameHUD::UpdateScoreboard()
{
	const bool bWanted = bShowScoreboard && !EndGameScreen && !PauseMenu && !ActiveSettings;
	if (bWanted && !Scoreboard)
	{
		Scoreboard = CreateWidget<UArenaScoreboardPanelWidget>(GetOwningPlayerController(), UArenaScoreboardPanelWidget::StaticClass());
		if (Scoreboard) Scoreboard->AddToViewport(5);
	}
	else if (!bWanted && Scoreboard)
	{
		Scoreboard->RemoveFromParent();
		Scoreboard = nullptr;
	}
}

void AArenaGameHUD::ScoreboardPageUp()
{
	if (Scoreboard) Scoreboard->ScrollRows(-1);
}

void AArenaGameHUD::ScoreboardPageDown()
{
	if (Scoreboard) Scoreboard->ScrollRows(1);
}
