// ArenaFramework
#pragma once
#include "Player/ArenaCharacter.h"
#include "ArenaTrainingTarget.generated.h"
class UArenaHealthSet;
class UArenaCombatSet;
class UTextRenderComponent;

/** Uses the character hit volume and normal damage execution, without a fighting bot. */
UCLASS()
class ARENAGAMEPLAY_API AArenaTrainingTarget : public AArenaCharacter
{
 GENERATED_BODY()
public:
 AArenaTrainingTarget(const FObjectInitializer& ObjectInitializer=FObjectInitializer::Get());
 virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
 virtual void BeginPlay() override;
 virtual void Tick(float DeltaSeconds) override;
 UFUNCTION(BlueprintCallable, Category="Arena|Training") void ResetTarget();
 UFUNCTION(BlueprintPure, Category="Arena|Training") float GetTargetHealth() const;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arena|Training") FName ModelName=TEXT("sarge");
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arena|Training") FString TargetName=TEXT("TARGET");
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arena|Training") FVector TrackOffset=FVector::ZeroVector;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arena|Training", meta=(ClampMin="1")) float TrackPeriod=4.f;
 UPROPERTY(BlueprintReadOnly, Category="Arena|Training") float DamageReceived=0;
 UPROPERTY(BlueprintReadOnly, Category="Arena|Training") int32 ResetCount=0;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UTextRenderComponent> StatusText;
protected:
 UPROPERTY() TObjectPtr<UArenaAbilitySystemComponent> TargetAbilitySystem;
 UPROPERTY() TObjectPtr<UArenaHealthSet> TargetHealth;
 UPROPERTY() TObjectPtr<UArenaCombatSet> TargetCombat;
 FVector HomeLocation;
 FTimerHandle ResetTimer;
 void OnTargetDamaged(AActor* EffectInstigator, float Damage);
 void OnTargetDestroyed(AActor* EffectInstigator, AActor* Causer, const FGameplayEffectSpec& Spec);
 void UpdateStatus();
};
