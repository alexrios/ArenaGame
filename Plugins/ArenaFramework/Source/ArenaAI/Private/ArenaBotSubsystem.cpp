// ArenaFramework

#include "ArenaBotSubsystem.h"

#include "ArenaBotController.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerState.h"
#include "Modes/ArenaGameMode.h"
#include "Player/ArenaPlayerState.h"
#include "Settings/ArenaDeveloperSettings.h"
#include "TimerManager.h"

namespace
{
	// OA cast (display name -> body model key). Only 11 of these 13 names map
	// to a genuine distinct body: "Grism" is a skin of sarge (scripts/bots.txt:
	// model sarge/classic) and "Hunter" has no body at all (models/players/hnt
	// is angelyss's shared texture folder, zero .md3 files in any pk3) - see
	// PLAN_OA_INTEGRATION.md for the full audit. Both reuse another body here,
	// same idiom stock OA uses (Grunt/S_Marine both = smarine, different skins).
	struct FBotCast { const TCHAR* Name; const TCHAR* Model; };
	const FBotCast BotCast[] = {
		{ TEXT("Sarge"), TEXT("sarge") },
		{ TEXT("Angelyss"), TEXT("angelyss") },
		{ TEXT("Major"), TEXT("major") },
		{ TEXT("Gargoyle"), TEXT("gargoyle") },
		{ TEXT("Grism"), TEXT("sarge") },
		{ TEXT("Kyonshi"), TEXT("kyonshi") },
		{ TEXT("Liz"), TEXT("liz") },
		{ TEXT("Neko"), TEXT("neko") },
		{ TEXT("Beret"), TEXT("beret") },
		{ TEXT("Assassin"), TEXT("assassin") },
		{ TEXT("Smarine"), TEXT("smarine") },
		{ TEXT("Sorceress"), TEXT("sorceress") },
		{ TEXT("Hunter"), TEXT("gargoyle") },
	};

	FAutoConsoleCommandWithWorldAndArgs GAddBotCommand(
		TEXT("Arena.AddBot"),
		TEXT("Adds bots to the match: Arena.AddBot [count=1] [skill=1..5]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World)
			{
				if (!World)
				{
					return;
				}
				const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
				const int32 Skill = Args.Num() > 1 ? FCString::Atoi(*Args[1])
					: GetDefault<UArenaDeveloperSettings>()->BotSkill;
				if (UArenaBotSubsystem* Subsystem = World->GetSubsystem<UArenaBotSubsystem>())
				{
					Subsystem->SpawnBots(FMath::Max(Count, 1), Skill);
				}
			}));
}

void UArenaBotSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Server game worlds only; give the match a moment to start.
	if (InWorld.GetNetMode() == NM_Client || !InWorld.GetAuthGameMode<AArenaGameMode>())
	{
		return;
	}

	// Travel URL can override the project defaults (?bots=N?botskill=1..5) -
	// this is how the create-game screen passes its choices along.
	const UArenaDeveloperSettings* Settings = GetDefault<UArenaDeveloperSettings>();
	const TCHAR* BotsOption = InWorld.URL.GetOption(TEXT("bots="), nullptr);
	const TCHAR* SkillOption = InWorld.URL.GetOption(TEXT("botskill="), nullptr);
	const int32 AutoFill = BotsOption ? FCString::Atoi(BotsOption) : Settings->BotCount;
	const int32 Skill = SkillOption ? FCString::Atoi(SkillOption) : Settings->BotSkill;

	if (AutoFill > 0)
	{
		InWorld.GetTimerManager().SetTimer(AutoFillTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this, AutoFill, Skill]()
			{
				SpawnBots(AutoFill, Skill);
			}),
			2.0f, false);
	}
}

void UArenaBotSubsystem::SpawnBots(int32 Count, int32 Skill)
{
	AArenaGameMode* GameMode = GetWorld()->GetAuthGameMode<AArenaGameMode>();
	if (!GameMode)
	{
		return;
	}

	for (int32 i = 0; i < Count; ++i)
	{
		AArenaBotController* Bot = GetWorld()->SpawnActor<AArenaBotController>();
		if (!Bot)
		{
			continue;
		}
		Bot->Skill = FMath::Clamp(Skill, 1, 5);
		if (AArenaPlayerState* PS = Bot->GetPlayerState<AArenaPlayerState>())
		{
			const int32 CastIndex = BotsSpawned % UE_ARRAY_COUNT(BotCast);
			const FBotCast& Cast = BotCast[CastIndex];
			PS->SetPlayerName(FString::Printf(TEXT("%s (bot)"), Cast.Name));
			PS->SetCharacterModel(FName(Cast.Model));
		}
		++BotsSpawned;
		GameMode->RestartPlayer(Bot);
		UE_LOG(LogTemp, Log, TEXT("[Arena] bot joined: %s (skill %d)"),
			Bot->GetPlayerState<APlayerState>() ? *Bot->GetPlayerState<APlayerState>()->GetPlayerName() : TEXT("?"),
			Bot->Skill);
	}
}
