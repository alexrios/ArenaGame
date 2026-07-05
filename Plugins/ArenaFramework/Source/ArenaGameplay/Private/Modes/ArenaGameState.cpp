// ArenaFramework

#include "Modes/ArenaGameState.h"

#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

AArenaGameState::AArenaGameState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void AArenaGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArenaGameState, FragLimit);
	DOREPLIFETIME(AArenaGameState, TimeLimitSeconds);
	DOREPLIFETIME(AArenaGameState, MatchStartServerTime);
	DOREPLIFETIME(AArenaGameState, bWarmup);
	DOREPLIFETIME(AArenaGameState, WarmupEndServerTime);
	DOREPLIFETIME(AArenaGameState, WinnerName);
	DOREPLIFETIME(AArenaGameState, bTeamGame);
	DOREPLIFETIME(AArenaGameState, bFriendlyFire);
	DOREPLIFETIME(AArenaGameState, TeamScores);
}

float AArenaGameState::GetMatchClockSeconds() const
{
	const float Elapsed = GetServerWorldTimeSeconds() - MatchStartServerTime;
	return TimeLimitSeconds > 0 ? TimeLimitSeconds - Elapsed : Elapsed;
}

void AArenaGameState::MulticastKillFeed_Implementation(
	const FString& KillerName, const FString& VictimName, FGameplayTag ModTag, bool bSuicide)
{
	FArenaKillFeedEntry Entry;
	Entry.KillerName = KillerName;
	Entry.VictimName = VictimName;
	Entry.ModTag = ModTag;
	Entry.bSuicide = bSuicide;
	Entry.Time = GetWorld()->GetTimeSeconds();
	KillFeed.Add(Entry);

	if (KillFeed.Num() > 16)
	{
		KillFeed.RemoveAt(0, KillFeed.Num() - 16);
	}
}

void AArenaGameState::MulticastPlayAnnouncer_Implementation(FName Cue)
{
	const FString CueStr = Cue.ToString();
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Sounds/Announcer/S_VO_%s.S_VO_%s"), *CueStr, *CueStr);
	if (USoundBase* Sound = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad()))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}
