// ArenaFramework

#include "Modes/ArenaTeamGameMode.h"

#include "Modes/ArenaGameState.h"
#include "Player/ArenaPlayerState.h"

namespace
{
	const TCHAR* TeamNames[2] = { TEXT("RED"), TEXT("BLUE") };
}

void AArenaTeamGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();

	if (AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		GS->bTeamGame = true;
		GS->TeamScores = { 0, 0 };
	}
}

int32 AArenaTeamGameMode::CountTeamMembers(uint8 TeamId) const
{
	int32 Count = 0;
	if (const AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		for (const APlayerState* PS : GS->PlayerArray)
		{
			if (const AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
			{
				Count += ArenaPS->TeamId == TeamId ? 1 : 0;
			}
		}
	}
	return Count;
}

void AArenaTeamGameMode::RestartPlayer(AController* NewPlayer)
{
	// Auto-balance on first spawn.
	if (AArenaPlayerState* ArenaPS = NewPlayer ? NewPlayer->GetPlayerState<AArenaPlayerState>() : nullptr)
	{
		if (ArenaPS->TeamId == AArenaPlayerState::NoTeam)
		{
			ArenaPS->SetTeamId(CountTeamMembers(0) <= CountTeamMembers(1) ? 0 : 1);
			UE_LOG(LogTemp, Log, TEXT("[Arena] %s joined team %s"),
				*ArenaPS->GetPlayerName(), TeamNames[ArenaPS->TeamId]);
		}
	}
	Super::RestartPlayer(NewPlayer);
}

void AArenaTeamGameMode::AddTeamScore(uint8 TeamId, int32 Delta)
{
	AArenaGameState* GS = GetGameState<AArenaGameState>();
	if (GS && GS->TeamScores.IsValidIndex(TeamId))
	{
		GS->TeamScores[TeamId] += Delta;
		UE_LOG(LogTemp, Log, TEXT("[Arena] team scores: RED %d - BLUE %d"),
			GS->TeamScores[0], GS->TeamScores[1]);
	}
}

void AArenaTeamGameMode::ScoreKill(AArenaPlayerState* KillerPS, AArenaPlayerState* VictimPS, bool bSuicide)
{
	// GT_TEAM: enemy kill +1 (player and team); teamkill/suicide -1 (Q3).
	if (bSuicide)
	{
		if (VictimPS)
		{
			VictimPS->SetScore(VictimPS->GetScore() - 1);
			AddTeamScore(VictimPS->TeamId, -1);
		}
		return;
	}

	if (!KillerPS)
	{
		return;
	}

	if (KillerPS->IsSameTeam(VictimPS))
	{
		KillerPS->SetScore(KillerPS->GetScore() - 1);
		AddTeamScore(KillerPS->TeamId, -1);
	}
	else
	{
		KillerPS->SetScore(KillerPS->GetScore() + 1);
		KillerPS->Kills++;
		AddTeamScore(KillerPS->TeamId, +1);
	}
}

void AArenaTeamGameMode::CheckWinConditions()
{
	if (!IsMatchInProgress())
	{
		return;
	}

	AArenaGameState* GS = GetGameState<AArenaGameState>();
	if (!GS || GS->bWarmup || GS->TeamScores.Num() < 2)
	{
		return;
	}

	const int32 Red = GS->TeamScores[0];
	const int32 Blue = GS->TeamScores[1];
	const uint8 Leader = Red >= Blue ? 0 : 1;
	const bool bTied = Red == Blue;

	if (GS->FragLimit > 0 && GS->TeamScores[Leader] >= GS->FragLimit)
	{
		EndArenaMatchByName(TeamNames[Leader], GS->TeamScores[Leader]);
		return;
	}

	if (GS->TimeLimitSeconds > 0 &&
		GS->GetServerWorldTimeSeconds() - GS->MatchStartServerTime >= GS->TimeLimitSeconds)
	{
		if (!bTied)
		{
			EndArenaMatchByName(TeamNames[Leader], GS->TeamScores[Leader]);
		}
		// tied: sudden death, keep polling (Q3)
	}
}
