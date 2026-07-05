// ArenaFramework

#include "Modes/ArenaCTFGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Modes/ArenaFlag.h"
#include "Modes/ArenaGameState.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"

void AArenaCTFGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// The team "score limit" is captures in CTF (Q3 capturelimit 8).
	FragLimit = UGameplayStatics::GetIntOption(Options, TEXT("capturelimit"), 8);
}

AArenaFlag* AArenaCTFGameMode::FindFlag(uint8 TeamId) const
{
	for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
	{
		if (It->TeamId == TeamId)
		{
			return *It;
		}
	}
	return nullptr;
}

AArenaFlag* AArenaCTFGameMode::FindFlagCarriedBy(const APawn* Pawn) const
{
	for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
	{
		if (It->GetCarrier() == Pawn)
		{
			return *It;
		}
	}
	return nullptr;
}

void AArenaCTFGameMode::TryCapture(AArenaCharacter* Toucher, AArenaPlayerState* ToucherPS)
{
	AArenaFlag* CarriedFlag = FindFlagCarriedBy(Toucher);
	if (!CarriedFlag || !IsMatchInProgress())
	{
		return; // not carrying the enemy flag
	}

	CarriedFlag->ReturnHome();

	// Warmup captures reset the flag but never score.
	const AArenaGameState* GS = GetGameState<AArenaGameState>();
	if (GS && GS->bWarmup)
	{
		return;
	}

	ToucherPS->SetScore(ToucherPS->GetScore() + 5); // CTF_CAPTURE_BONUS (g_team.h:41)
	AddTeamScore(ToucherPS->TeamId, +1);
	NotifyFlagEvent(FString::Printf(TEXT("%s CAPTURED the flag! (%s)"),
		*ToucherPS->GetPlayerName(), ToucherPS->TeamId == 0 ? TEXT("RED") : TEXT("BLUE")));

	CheckWinConditions();
}

void AArenaCTFGameMode::NotifyFlagEvent(const FString& Message)
{
	UE_LOG(LogTemp, Log, TEXT("[Arena][CTF] %s"), *Message);
	if (AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		GS->MulticastKillFeed(FString(), Message, FGameplayTag(), true); // reuse feed as event ticker
	}
}

void AArenaCTFGameMode::ScoreKill(AArenaPlayerState* KillerPS, AArenaPlayerState* VictimPS, bool bSuicide)
{
	// Individual frags only; team score comes from captures (Q3 GT_CTF).
	AArenaGameMode::ScoreKill(KillerPS, VictimPS, bSuicide);
}

void AArenaCTFGameMode::EndWarmup()
{
	Super::EndWarmup();

	for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
	{
		It->ReturnHome();
	}
}

void AArenaCTFGameMode::PlayerKilled(AController* VictimController, AActor* Killer, const FGameplayTagContainer& ModTags)
{
	// Carrier death: leave the flag at the death spot before the corpse detaches.
	if (VictimController)
	{
		if (const APawn* VictimPawn = VictimController->GetPawn())
		{
			if (AArenaFlag* Flag = FindFlagCarriedBy(VictimPawn))
			{
				Flag->Drop(VictimPawn->GetActorLocation());
				NotifyFlagEvent(FString::Printf(TEXT("%s flag DROPPED"),
					Flag->TeamId == 0 ? TEXT("RED") : TEXT("BLUE")));
			}
		}
	}

	Super::PlayerKilled(VictimController, Killer, ModTags);
}

AActor* AArenaCTFGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Team spawns: PlayerStarts tagged "Team0"/"Team1" by the map script.
	const AArenaPlayerState* PS = Player ? Player->GetPlayerState<AArenaPlayerState>() : nullptr;
	if (PS && PS->TeamId != AArenaPlayerState::NoTeam)
	{
		const FName TeamTag(*FString::Printf(TEXT("Team%d"), PS->TeamId));
		TArray<APlayerStart*> TeamStarts;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TeamTag))
			{
				TeamStarts.Add(*It);
			}
		}
		if (!TeamStarts.IsEmpty())
		{
			return TeamStarts[FMath::RandRange(0, TeamStarts.Num() - 1)];
		}
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}
