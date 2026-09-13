// ArenaFramework
#pragma once
#include "Modes/ArenaGameMode.h"
#include "ArenaTrainingGameMode.generated.h"

/** Endless offline practice, with the same weapon and movement rules as a match. */
UCLASS()
class ARENAGAMEPLAY_API AArenaTrainingGameMode : public AArenaGameMode
{
 GENERATED_BODY()
public:
 virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
 virtual void StartPlay() override;
 virtual void RestartPlayer(AController* NewPlayer) override;
 UFUNCTION(BlueprintCallable, Category="Arena|Training", meta=(WorldContext="WorldContextObject"))
 static void OpenTraining(UObject* WorldContextObject);
 void RecordDamage(float Damage);
 void RecordTargetDestroyed();
 UPROPERTY(BlueprintReadOnly, Category="Arena|Training") float TotalDamage = 0;
 UPROPERTY(BlueprintReadOnly, Category="Arena|Training") int32 TargetsDestroyed = 0;
protected:
 virtual void CheckWinConditions() override {}
 virtual void ScoreKill(AArenaPlayerState*, AArenaPlayerState*, bool) override {}
 void RefillSupplies();
 FTimerHandle SuppliesTimer;
};
