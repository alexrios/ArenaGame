// ArenaFramework

#include "Modes/ArenaDuelGameMode.h"

#include "Modes/ArenaGameState.h"
#include "Player/ArenaPlayerState.h"

int32 AArenaDuelGameMode::MaxQueueIndex() const
{
	int32 Max = -1;
	if (const AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		for (const APlayerState* PS : GS->PlayerArray)
		{
			if (const AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
			{
				Max = FMath::Max(Max, ArenaPS->DuelQueueIndex);
			}
		}
	}
	return Max;
}

TArray<AArenaPlayerState*> AArenaDuelGameMode::GetActiveDuelers() const
{
	TArray<AArenaPlayerState*> Queue;
	if (const AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS); ArenaPS && ArenaPS->DuelQueueIndex >= 0)
			{
				Queue.Add(ArenaPS);
			}
		}
	}
	Queue.Sort([](const AArenaPlayerState& A, const AArenaPlayerState& B)
	{
		return A.DuelQueueIndex < B.DuelQueueIndex;
	});
	if (Queue.Num() > 2)
	{
		Queue.SetNum(2);
	}
	return Queue;
}

bool AArenaDuelGameMode::IsActiveDueler(const AArenaPlayerState* PS) const
{
	return PS && GetActiveDuelers().Contains(PS);
}

void AArenaDuelGameMode::Logout(AController* Exiting)
{
	AArenaPlayerState* ExitingPS = Exiting ? Exiting->GetPlayerState<AArenaPlayerState>() : nullptr;
	if (IsMatchInProgress() && ExitingPS && IsActiveDueler(ExitingPS))
	{
		TArray<AArenaPlayerState*> Duelers = GetActiveDuelers();
		Duelers.Remove(ExitingPS);
		if (Duelers.Num() == 1)
		{
			UE_LOG(LogTemp, Log, TEXT("[Arena][Duel] %s disconnected mid-bout, awarding the bout to %s"),
				*ExitingPS->GetPlayerName(), *Duelers[0]->GetPlayerName());
			EndArenaMatch(Duelers[0]);
		}
	}

	Super::Logout(Exiting);
}

void AArenaDuelGameMode::RestartPlayer(AController* NewPlayer)
{
	AArenaPlayerState* ArenaPS = NewPlayer ? NewPlayer->GetPlayerState<AArenaPlayerState>() : nullptr;
	if (!ArenaPS)
	{
		return;
	}

	if (ArenaPS->DuelQueueIndex < 0)
	{
		ArenaPS->DuelQueueIndex = MaxQueueIndex() + 1;
	}

	if (IsActiveDueler(ArenaPS))
	{
		Super::RestartPlayer(NewPlayer);
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("[Arena][Duel] %s waits in the queue (slot %d)"),
			*ArenaPS->GetPlayerName(), ArenaPS->DuelQueueIndex);
	}
}

void AArenaDuelGameMode::CheckWinConditions()
{
	if (!IsMatchInProgress())
	{
		return;
	}
	AArenaGameState* GS = GetGameState<AArenaGameState>();
	if (!GS || GS->bWarmup)
	{
		return;
	}

	TArray<AArenaPlayerState*> Duelers = GetActiveDuelers();
	if (Duelers.Num() < 2)
	{
		return; // nobody to lose to yet
	}

	AArenaPlayerState* Leader = Duelers[0]->GetScore() >= Duelers[1]->GetScore() ? Duelers[0] : Duelers[1];
	const bool bTied = Duelers[0]->GetScore() == Duelers[1]->GetScore();

	if (GS->FragLimit > 0 && Leader->GetScore() >= GS->FragLimit)
	{
		EndArenaMatch(Leader);
		return;
	}

	if (GS->TimeLimitSeconds > 0 &&
		GS->GetServerWorldTimeSeconds() - GS->MatchStartServerTime >= GS->TimeLimitSeconds && !bTied)
	{
		EndArenaMatch(Leader); // tied: sudden death plays on
	}
}

void AArenaDuelGameMode::TravelToRestart()
{
	AArenaGameState* GS = GetGameState<AArenaGameState>();
	if (!GS)
	{
		Super::TravelToRestart();
		return;
	}

	// Loser (the active dueler who isn't the recorded winner) to the back.
	for (AArenaPlayerState* Dueler : GetActiveDuelers())
	{
		if (Dueler->GetPlayerName() != GS->WinnerName)
		{
			Dueler->DuelQueueIndex = MaxQueueIndex() + 1;
			UE_LOG(LogTemp, Log, TEXT("[Arena][Duel] %s to the back of the queue (slot %d)"),
				*Dueler->GetPlayerName(), Dueler->DuelQueueIndex);
		}
	}

	// Soft restart in place: wipe scores, clear corpses/pawns, re-enter InProgress
	// (which re-seeds the GameState and re-runs warmup), then spawn the new pair.
	for (APlayerState* PS : GS->PlayerArray)
	{
		if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
		{
			ArenaPS->SetScore(0);
			ArenaPS->Kills = 0;
			ArenaPS->Deaths = 0;
			ArenaPS->bHasDeathLocation = false;
		}
	}
	GS->WinnerName.Empty();

	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		if (AController* Controller = It->Get())
		{
			if (APawn* OldPawn = Controller->GetPawn())
			{
				OldPawn->Destroy();
			}
		}
	}

	SetMatchState(MatchState::InProgress); // HandleMatchHasStarted re-seeds + warmup

	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		if (AController* Controller = It->Get(); Controller && Controller->PlayerState && !Controller->GetPawn())
		{
			RestartPlayer(Controller); // gate keeps the queue pawnless
		}
	}
}
