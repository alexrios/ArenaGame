// ArenaFramework

#include "Menu/ArenaMenuGameMode.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/SpectatorPawn.h"
#include "Menu/ArenaMainMenuWidget.h"
#include "Kismet/GameplayStatics.h"

void AArenaMenuHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	if (UUserWidget* Menu = CreateWidget<UArenaMainMenuWidget>(PC, UArenaMainMenuWidget::StaticClass()))
	{
		TArray<AActor*> Cameras;
		UGameplayStatics::GetAllActorsWithTag(this, TEXT("ArenaMenuCamera"), Cameras);
		if (!Cameras.IsEmpty()) PC->SetViewTarget(Cameras[0]);
		Menu->AddToViewport();
		PC->SetShowMouseCursor(true);
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Menu->TakeWidget());
		PC->SetInputMode(InputMode);
	}
}

AArenaMenuGameMode::AArenaMenuGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	HUDClass = AArenaMenuHUD::StaticClass();
}
