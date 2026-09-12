// ArenaFramework
#pragma once

#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "ArenaCombatEffect.generated.h"

class AArenaCharacter;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** One server-resolved pellet, including a miss endpoint for visible tracers. */
USTRUCT()
struct FArenaShotVisual
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize End = FVector::ZeroVector;
	UPROPERTY() FVector_NetQuantizeNormal Normal = FVector::UpVector;
	UPROPERTY() bool bHit = false;
};

/** Short-lived local visuals. Damage and hit detection remain in the fire ability. */
UCLASS(Transient, NotPlaceable)
class ARENAGAMEPLAY_API AArenaCombatEffect : public AActor
{
	GENERATED_BODY()
public:
	AArenaCombatEffect();
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category="Arena|Effects", meta=(WorldContext="WorldContext"))
	static AArenaCombatEffect* SpawnBurst(const UObject* WorldContext, FVector Location,
		FLinearColor Color, float Radius = 60.0f, float Lifetime = 0.35f);

	static AArenaCombatEffect* SpawnBeam(AArenaCharacter* Source, FVector End, int32 WeaponSlot);
	void RefreshBeam(FVector End);
	static FLinearColor WeaponColor(int32 WeaponSlot);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arena|Effects")
	TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arena|Effects")
	TObjectPtr<UInstancedStaticMeshComponent> Pieces;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arena|Effects")
	bool bBeam = false;

private:
	void SetColor(FLinearColor Color);
	void UpdateBeamGeometry();
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UMaterialInterface> EffectMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
	TWeakObjectPtr<AArenaCharacter> BeamSource;
	TArray<FVector> SparkDirections;
	FVector BeamStart = FVector::ZeroVector;
	FVector BeamEnd = FVector::ZeroVector;
	float Age = 0.0f;
	float Duration = 0.35f;
	float BurstRadius = 60.0f;
	int32 Slot = 0;
};
