// ArenaFramework

#include "Modes/ArenaGameMode.h"

#include "Modes/ArenaGameState.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaPlayerController.h"
#include "Player/ArenaPlayerState.h"

AArenaGameMode::AArenaGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	GameStateClass = AArenaGameState::StaticClass();
	PlayerControllerClass = AArenaPlayerController::StaticClass();
	PlayerStateClass = AArenaPlayerState::StaticClass();
	DefaultPawnClass = AArenaCharacter::StaticClass();
	HUDClass = AArenaDebugHUD::StaticClass();
}

void AArenaGameMode::PlayerKilled(AController* VictimController, AActor* Killer, const FGameplayTagContainer& ModTags)
{
	// TODO(M4): ScoreKill - frag/suicide scoring, kill-feed message broadcast.
	UE_LOG(LogTemp, Log, TEXT("[Arena] %s was killed by %s (%s)"),
		*GetNameSafe(VictimController), *GetNameSafe(Killer), *ModTags.ToStringSimple());

	if (VictimController)
	{
		FTimerHandle Unused;
		GetWorldTimerManager().SetTimer(Unused,
			FTimerDelegate::CreateUObject(this, &AArenaGameMode::RespawnPlayer, VictimController),
			RespawnDelay, false);
	}
}

void AArenaGameMode::RespawnPlayer(AController* Controller)
{
	if (IsValid(Controller) && !Controller->GetPawn())
	{
		// TODO(M2b): Q3 spawn selection - random among spawn points farthest from killer.
		RestartPlayer(Controller);
	}
}
