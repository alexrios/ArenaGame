// ArenaFramework

#include "Modes/ArenaGameMode.h"

#include "ArenaGameplayTags.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Modes/ArenaGameState.h"
#include "NavigationSystem.h"
#include "Settings/ArenaDeveloperSettings.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaDebugHUD.h"
#include "Player/ArenaPlayerController.h"
#include "Player/ArenaPlayerState.h"

namespace
{
	// Quick-jump to the offline weapon test range (Tools/CreateTestRange.py):
	// endless FFA, no warmup, 2 stationary target-dummy bots. Works from any
	// map including the main menu.
	FAutoConsoleCommandWithWorldAndArgs GTestRangeCommand(
		TEXT("Arena.TestRange"),
		TEXT("Opens L_TestRange offline: 2 passive target bots, all weapons, no limits."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World)
			{
				if (World)
				{
					UGameplayStatics::OpenLevel(World, TEXT("/Game/Arena/Maps/L_TestRange"), true,
						TEXT("game=ffa?bots=2?botskill=1?passivebots?warmup=0?fraglimit=0?timelimit=0"));
				}
			}));
}

AArenaGameMode::AArenaGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	GameStateClass = AArenaGameState::StaticClass();
	PlayerControllerClass = AArenaPlayerController::StaticClass();
	PlayerStateClass = AArenaPlayerState::StaticClass();
	DefaultPawnClass = AArenaCharacter::StaticClass();
	HUDClass = AArenaDebugHUD::StaticClass();
}

void AArenaGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const UArenaDeveloperSettings* Settings = GetDefault<UArenaDeveloperSettings>();
	FragLimit = UGameplayStatics::GetIntOption(Options, TEXT("fraglimit"), Settings->FragLimit);
	TimeLimitSeconds = UGameplayStatics::GetIntOption(Options, TEXT("timelimit"), Settings->TimeLimitMinutes) * 60;
	WarmupSeconds = UGameplayStatics::GetIntOption(Options, TEXT("warmup"),
		FMath::RoundToInt(Settings->WarmupDuration));

	// Widget-capable HUD from ArenaUI (soft ref: no upward module dependency).
	if (!Settings->MatchHUDClassOverride.IsNull())
	{
		if (UClass* LoadedHUD = Settings->MatchHUDClassOverride.LoadSynchronous())
		{
			HUDClass = LoadedHUD;
		}
	}
}

void AArenaGameMode::RequestImmediateRestart()
{
	if (GetMatchState() == MatchState::WaitingPostMatch)
	{
		GetWorldTimerManager().ClearTimer(RestartTimerHandle);
		TravelToRestart();
	}
}

void AArenaGameMode::StartPlay()
{
	Super::StartPlay();

	// Script-authored maps ship with an EMPTY saved navmesh (headless authoring never
	// bakes tiles) and Dynamic runtime generation only rebuilds dirtied areas, so
	// without this every bot path fails ("start point not on navmesh") and bots
	// freeze at spawn. Kick a full build once the world is up.
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		NavSys->Build();
	}
}

void AArenaGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();

	if (AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		GS->FragLimit = FragLimit;
		GS->TimeLimitSeconds = TimeLimitSeconds;
		GS->MatchStartServerTime = GS->GetServerWorldTimeSeconds();

		// Warmup (Q3 g_warmup): play starts immediately but nothing counts until
		// the countdown expires and EndWarmup wipes the slate. ?warmup=0 skips.
		if (WarmupSeconds > 0.0f)
		{
			GS->bWarmup = true;
			GS->WarmupEndServerTime = GS->GetServerWorldTimeSeconds() + WarmupSeconds;
			GetWorldTimerManager().SetTimer(WarmupTimerHandle, this, &AArenaGameMode::EndWarmup,
				WarmupSeconds, false);
			UE_LOG(LogTemp, Log, TEXT("[Arena] warmup: %.0fs"), WarmupSeconds);
		}
	}

	GetWorldTimerManager().SetTimer(WinCheckTimerHandle, this, &AArenaGameMode::CheckWinConditions, 1.0f, true);
}

void AArenaGameMode::EndWarmup()
{
	AArenaGameState* GS = GetGameState<AArenaGameState>();
	if (!GS || !GS->bWarmup)
	{
		return;
	}

	// Wipe warmup scoring.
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
	for (int32& TeamScore : GS->TeamScores)
	{
		TeamScore = 0;
	}

	// Fresh spawns for everyone (dead pawns already have respawn timers running).
	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		if (AController* Controller = It->Get(); Controller && Controller->PlayerState)
		{
			if (APawn* OldPawn = Controller->GetPawn())
			{
				OldPawn->Destroy();
			}
			RestartPlayer(Controller);
		}
	}

	GS->bWarmup = false;
	GS->MatchStartServerTime = GS->GetServerWorldTimeSeconds(); // clock starts now
	GS->MulticastKillFeed(FString(), TEXT("FIGHT!"), FGameplayTag(), true);
	GS->MulticastPlayAnnouncer(TEXT("Fight"));
	UE_LOG(LogTemp, Log, TEXT("[Arena] warmup over - FIGHT"));
}

void AArenaGameMode::PlayerKilled(AController* VictimController, AActor* Killer, const FGameplayTagContainer& ModTags)
{
	if (!IsMatchInProgress() || !VictimController)
	{
		return; // intermission: scoring and respawns are frozen (Q3)
	}

	AArenaPlayerState* VictimPS = VictimController->GetPlayerState<AArenaPlayerState>();
	AArenaPlayerState* KillerPS = Cast<AArenaPlayerState>(Killer);
	const bool bSuicide = !KillerPS || KillerPS == VictimPS ||
		ModTags.HasTag(ArenaGameplayTags::Damage_Environmental);

	AArenaGameState* GS = GetGameState<AArenaGameState>();
	const bool bScoringOpen = !GS || !GS->bWarmup;

	// Q3 scoring: frag +1, suicide/world-death -1 (g_combat.c:513). Warmup kills
	// still feed/respawn but never count.
	if (VictimPS)
	{
		if (bScoringOpen)
		{
			VictimPS->Deaths++;
		}
		if (const APawn* Corpse = VictimController->GetPawn())
		{
			VictimPS->LastDeathLocation = Corpse->GetActorLocation(); // spawn selection avoids it
			VictimPS->bHasDeathLocation = true;
		}
	}
	if (bScoringOpen)
	{
		ScoreKill(KillerPS, VictimPS, bSuicide);
	}

	// Kill feed: first Arena.Damage.Mod.* tag identifies the weapon.
	FGameplayTag ModTag;
	for (const FGameplayTag& Tag : ModTags)
	{
		if (Tag.ToString().StartsWith(TEXT("Arena.Damage.Mod")))
		{
			ModTag = Tag;
			break;
		}
	}
	if (GS)
	{
		GS->MulticastKillFeed(
			bSuicide ? FString() : KillerPS->GetPlayerName(),
			VictimPS ? VictimPS->GetPlayerName() : TEXT("?"),
			ModTag, bSuicide);

		// Awards (M8): Excellent = 2 frags within 3s (CARNAGE_REWARD_TIME);
		// Humiliation = gauntlet kill (g_combat.c:518-543).
		if (bScoringOpen && !bSuicide && KillerPS)
		{
			const float Now = GetWorld()->GetTimeSeconds();
			if (Now - KillerPS->LastKillTime < 3.0f)
			{
				GS->MulticastKillFeed(FString(),
					FString::Printf(TEXT("%s: EXCELLENT!"), *KillerPS->GetPlayerName()),
					FGameplayTag(), true);
				GS->MulticastPlayAnnouncer(TEXT("Excellent"));
			}
			if (ModTag == ArenaGameplayTags::Mod_Gauntlet)
			{
				GS->MulticastKillFeed(FString(),
					FString::Printf(TEXT("%s: HUMILIATION!"), *KillerPS->GetPlayerName()),
					FGameplayTag(), true);
				GS->MulticastPlayAnnouncer(TEXT("Humiliation"));
			}
			KillerPS->LastKillTime = Now;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Arena] %s (%d) fragged %s (%s%s)"),
		KillerPS ? *KillerPS->GetPlayerName() : TEXT("world"),
		KillerPS ? (int32)KillerPS->GetScore() : 0,
		VictimPS ? *VictimPS->GetPlayerName() : TEXT("?"),
		*ModTags.ToStringSimple(), bSuicide ? TEXT(", suicide") : TEXT(""));

	FTimerHandle Unused;
	GetWorldTimerManager().SetTimer(Unused,
		FTimerDelegate::CreateUObject(this, &AArenaGameMode::RespawnPlayer, VictimController),
		RespawnDelay, false);

	CheckWinConditions();
}

void AArenaGameMode::ScoreKill(AArenaPlayerState* KillerPS, AArenaPlayerState* VictimPS, bool bSuicide)
{
	// FFA (g_combat.c:513): frag +1, suicide -1.
	if (bSuicide)
	{
		if (VictimPS)
		{
			VictimPS->SetScore(VictimPS->GetScore() - 1);
		}
	}
	else if (KillerPS)
	{
		KillerPS->SetScore(KillerPS->GetScore() + 1);
		KillerPS->Kills++;
	}
}

UClass* AArenaGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const UArenaDeveloperSettings* Settings = GetDefault<UArenaDeveloperSettings>();
	if (!Settings->DefaultPawnClassOverride.IsNull())
	{
		if (UClass* Loaded = Settings->DefaultPawnClassOverride.LoadSynchronous())
		{
			return Loaded;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

void AArenaGameMode::CheckWinConditions()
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

	AArenaPlayerState* Leader = nullptr;
	int32 LeadersAtTop = 0;
	for (APlayerState* PS : GS->PlayerArray)
	{
		if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
		{
			if (!Leader || ArenaPS->GetScore() > Leader->GetScore())
			{
				Leader = ArenaPS;
				LeadersAtTop = 1;
			}
			else if (ArenaPS->GetScore() == Leader->GetScore())
			{
				++LeadersAtTop;
			}
		}
	}
	if (!Leader)
	{
		return;
	}

	// Limits are read from GameState (single source of truth; runtime-tunable).
	// Fraglimit: reaching it ends the match immediately (Q3 has no tie check here).
	if (GS->FragLimit > 0 && Leader->GetScore() >= GS->FragLimit)
	{
		EndArenaMatch(Leader);
		return;
	}

	// Timelimit: end unless the lead is tied - sudden death plays on until untied.
	if (GS->TimeLimitSeconds > 0 &&
		GS->GetServerWorldTimeSeconds() - GS->MatchStartServerTime >= GS->TimeLimitSeconds)
	{
		if (LeadersAtTop == 1)
		{
			EndArenaMatch(Leader);
		}
		// else: sudden death - keep polling
	}
}

void AArenaGameMode::EndArenaMatch(AArenaPlayerState* Winner)
{
	EndArenaMatchByName(Winner ? Winner->GetPlayerName() : TEXT("?"),
		Winner ? FMath::RoundToInt(Winner->GetScore()) : 0);
}

void AArenaGameMode::EndArenaMatchByName(const FString& WinnerName, int32 WinnerScore)
{
	if (AArenaGameState* GS = GetGameState<AArenaGameState>())
	{
		GS->WinnerName = WinnerName;
	}
	UE_LOG(LogTemp, Log, TEXT("[Arena] MATCH OVER - winner: %s (%d)"), *WinnerName, WinnerScore);

	// YouWin/YouLose is per-client (unlike Fight/Excellent, everyone hears a
	// different line) - real players only, bots have no AArenaPlayerController.
	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		AArenaPlayerController* PC = Cast<AArenaPlayerController>(It->Get());
		const AArenaPlayerState* PS = PC ? PC->GetPlayerState<AArenaPlayerState>() : nullptr;
		if (PS)
		{
			PC->ClientPlayAnnouncer(PS->GetPlayerName() == WinnerName ? TEXT("YouWin") : TEXT("YouLose"));
		}
	}

	GetWorldTimerManager().ClearTimer(WinCheckTimerHandle);
	EndMatch(); // -> WaitingPostMatch, replicated via GameState

	GetWorldTimerManager().SetTimer(RestartTimerHandle, this, &AArenaGameMode::TravelToRestart,
		PostMatchRestartDelay, false);
}

void AArenaGameMode::TravelToRestart()
{
	RestartGame(); // server-travels the map; fresh PlayerStates reset all scores
}

AActor* AArenaGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	const AArenaPlayerState* ArenaPS = Player ? Player->GetPlayerState<AArenaPlayerState>() : nullptr;

	// Starts tagged "PassiveBot" are reserved for target-dummy bots (test-range
	// maps): passive bots spawn only there when any exist, everyone else never does.
	static const FName PassiveBotTag(TEXT("PassiveBot"));
	const bool bWantsPassiveStart = ArenaPS && ArenaPS->bPassiveBot;
	bool bTaggedStartsExist = false;
	if (bWantsPassiveStart)
	{
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (It->PlayerStartTag == PassiveBotTag)
			{
				bTaggedStartsExist = true;
				break;
			}
		}
	}

	TArray<APlayerStart*> Candidates;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		APlayerStart* Start = *It;

		const bool bTagged = Start->PlayerStartTag == PassiveBotTag;
		if (bWantsPassiveStart && bTaggedStartsExist ? !bTagged : bTagged)
		{
			continue;
		}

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
	if (IsMatchInProgress() && IsValid(Controller) && !Controller->GetPawn())
	{
		// Q3 spawn selection (farthest-from-death-location, random among the
		// farthest half) lives in ChoosePlayerStart_Implementation, reached via
		// RestartPlayer's FindPlayerStart call below.
		RestartPlayer(Controller);
	}
}
