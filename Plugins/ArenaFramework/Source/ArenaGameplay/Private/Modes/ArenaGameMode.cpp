// ArenaFramework

#include "Modes/ArenaGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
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

	// Remember the death spot: spawn selection avoids it (Q3 anti-spawn-camping).
	if (VictimController)
	{
		if (AArenaPlayerState* ArenaPS = VictimController->GetPlayerState<AArenaPlayerState>())
		{
			if (const APawn* Corpse = VictimController->GetPawn())
			{
				ArenaPS->LastDeathLocation = Corpse->GetActorLocation();
				ArenaPS->bHasDeathLocation = true;
			}
		}
	}

	if (VictimController)
	{
		FTimerHandle Unused;
		GetWorldTimerManager().SetTimer(Unused,
			FTimerDelegate::CreateUObject(this, &AArenaGameMode::RespawnPlayer, VictimController),
			RespawnDelay, false);
	}
}

AActor* AArenaGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	TArray<APlayerStart*> Candidates;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		APlayerStart* Start = *It;

		// Skip occupied spots (Q3 avoids telefrags at selection time).
		bool bOccupied = false;
		for (TActorIterator<AArenaCharacter> Pawn(GetWorld()); Pawn; ++Pawn)
		{
			if (!Pawn->IsDead() &&
				FVector::DistSquared(Pawn->GetActorLocation(), Start->GetActorLocation()) < FMath::Square(150.0f))
			{
				bOccupied = true;
				break;
			}
		}
		if (!bOccupied)
		{
			Candidates.Add(Start);
		}
	}

	if (Candidates.IsEmpty())
	{
		return Super::ChoosePlayerStart_Implementation(Player); // all occupied: engine fallback
	}

	const AArenaPlayerState* ArenaPS = Player ? Player->GetPlayerState<AArenaPlayerState>() : nullptr;
	if (!ArenaPS || !ArenaPS->bHasDeathLocation)
	{
		return Candidates[FMath::RandRange(0, Candidates.Num() - 1)]; // initial spawn
	}

	// Farthest-from-death-spot half, then random within it.
	const FVector Avoid = ArenaPS->LastDeathLocation;
	Candidates.Sort([&Avoid](const APlayerStart& A, const APlayerStart& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Avoid) >
			FVector::DistSquared(B.GetActorLocation(), Avoid);
	});

	const int32 FarHalf = FMath::Max(1, FMath::DivideAndRoundUp(Candidates.Num(), 2));
	return Candidates[FMath::RandRange(0, FarHalf - 1)];
}

void AArenaGameMode::RespawnPlayer(AController* Controller)
{
	if (IsValid(Controller) && !Controller->GetPawn())
	{
		// TODO(M2b): Q3 spawn selection - random among spawn points farthest from killer.
		RestartPlayer(Controller);
	}
}
