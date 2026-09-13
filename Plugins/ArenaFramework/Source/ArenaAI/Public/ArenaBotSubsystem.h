// ArenaFramework

#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "ArenaBotSubsystem.generated.h"

/**
 * Bot lifecycle (g_bot.c analog): auto-fills the match with
 * UArenaDeveloperSettings::BotCount bots on the server, and backs the
 * `Arena.AddBot [n] [skill]` console command.
 */
UCLASS()
class ARENAAI_API UArenaBotSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	void SpawnBots(int32 Count, int32 Skill, bool bPassive = false);

private:
	FTimerHandle AutoFillTimerHandle;
	int32 BotsSpawned = 0;
};
