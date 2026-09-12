// ArenaFramework
#include "Weapons/ArenaCombatEffect.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/ArenaCharacter.h"
#include "UObject/ConstructorHelpers.h"

AArenaCombatEffect::AArenaCombatEffect()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = false;
	InitialLifeSpan = 0.5f;
	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	SetRootComponent(Core);
	Pieces = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Pieces"));
	Pieces->SetupAttachment(Core);
	for (UStaticMeshComponent* Mesh : {Core.Get(), static_cast<UStaticMeshComponent*>(Pieces.Get())})
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->bReceivesDecals = false;
		Mesh->bDisallowNanite = true;
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialAsset(TEXT("/Game/Arena/Materials/M_CombatFX.M_CombatFX"));
	Sphere = SphereAsset.Object;
	Cylinder = CylinderAsset.Object;
	EffectMaterial = MaterialAsset.Object;
	Core->SetStaticMesh(Sphere);
	Pieces->SetStaticMesh(Sphere);
}

FLinearColor AArenaCombatEffect::WeaponColor(int32 WeaponSlot)
{
	switch (WeaponSlot)
	{
	case 6: return FLinearColor(0.22f, 0.5f, 1.0f);
	case 7: return FLinearColor(0.08f, 1.0f, 0.62f);
	case 8: return FLinearColor(0.3f, 0.55f, 1.0f);
	default: return FLinearColor(1.0f, 0.3f, 0.045f);
	}
}

void AArenaCombatEffect::SetColor(FLinearColor Color)
{
	if (EffectMaterial)
	{
		DynamicMaterial = UMaterialInstanceDynamic::Create(EffectMaterial, this);
		DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		DynamicMaterial->SetScalarParameterValue(TEXT("Fade"), 1.0f);
		Core->SetMaterial(0, DynamicMaterial);
		Pieces->SetMaterial(0, DynamicMaterial);
	}
}

AArenaCombatEffect* AArenaCombatEffect::SpawnBurst(const UObject* WorldContext, FVector Location,
	FLinearColor Color, float Radius, float Lifetime)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer) return nullptr;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AArenaCombatEffect* FX = World->SpawnActor<AArenaCombatEffect>(Location, FRotator::ZeroRotator, Params);
	if (!FX) return nullptr;
	FX->Duration = FMath::Clamp(Lifetime, 0.05f, 1.0f);
	FX->BurstRadius = FMath::Clamp(Radius, 1.0f, 180.0f);
	FX->SetLifeSpan(FX->Duration);
	FX->SetColor(Color);
	FX->Pieces->SetAbsolute(true, true, true);
	FX->Pieces->SetWorldTransform(FTransform::Identity);
	for (int32 i = 0; i < 8; ++i)
	{
		FX->SparkDirections.Add(FMath::VRand());
		FX->Pieces->AddInstance(FTransform(FQuat::Identity, Location, FVector(0.01f)), true);
	}
	FX->Tick(0.0f);
	return FX;
}

AArenaCombatEffect* AArenaCombatEffect::SpawnBeam(AArenaCharacter* Source, FVector End, int32 WeaponSlot)
{
	if (!Source || Source->GetNetMode() == NM_DedicatedServer) return nullptr;
	FActorSpawnParameters Params;
	Params.Owner = Source;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AArenaCombatEffect* FX = Source->GetWorld()->SpawnActor<AArenaCombatEffect>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!FX) return nullptr;
	FX->bBeam = true;
	FX->Slot = WeaponSlot;
	FX->BeamStart = Source->GetWeaponMuzzleLocation();
	FX->BeamEnd = End;
	FX->Duration = WeaponSlot == 6 ? 0.14f : WeaponSlot == 7 ? 0.3f : 0.07f;
	if (WeaponSlot == 6) FX->BeamSource = Source;
	FX->Core->SetVisibility(false);
	FX->Pieces->SetAbsolute(true, true, true);
	FX->Pieces->SetWorldTransform(FTransform::Identity);
	FX->Pieces->SetStaticMesh(FX->Cylinder);
	FX->SetColor(WeaponColor(WeaponSlot));
	const int32 Count = WeaponSlot == 6 ? 8 : 1;
	for (int32 i = 0; i < Count; ++i) FX->Pieces->AddInstance(FTransform::Identity, true);
	FX->SetLifeSpan(FX->Duration);
	FX->UpdateBeamGeometry();
	return FX;
}

void AArenaCombatEffect::RefreshBeam(FVector End)
{
	BeamEnd = End;
	Age = 0.0f;
	SetLifeSpan(Duration);
	UpdateBeamGeometry();
}

void AArenaCombatEffect::UpdateBeamGeometry()
{
	if (BeamSource.IsValid()) BeamStart = BeamSource->GetWeaponMuzzleLocation();
	const int32 Count = Pieces->GetInstanceCount();
	FVector Previous = BeamStart;
	const FVector Direction = (BeamEnd - BeamStart).GetSafeNormal();
	FVector Side, Up;
	Direction.FindBestAxisVectors(Side, Up);
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Count; ++i)
	{
		const float Alpha = float(i + 1) / Count;
		FVector Next = FMath::Lerp(BeamStart, BeamEnd, Alpha);
		if (Slot == 6 && i + 1 < Count)
		{
			Next += (Side * FMath::Sin(Time * 75.0f + i * 5.1f) + Up * FMath::Cos(Time * 61.0f + i * 3.7f)) * 5.0f;
		}
		const FVector Delta = Next - Previous;
		const float Width = Slot == 6 ? 2.8f : Slot == 7 ? 3.5f : 1.2f;
		const FTransform Transform(FRotationMatrix::MakeFromZ(Delta).ToQuat(), (Previous + Next) * 0.5f,
			FVector(Width / 100.0f, Width / 100.0f, FMath::Max(Delta.Size(), 0.1) / 100.0));
		Pieces->UpdateInstanceTransform(i, Transform, true, i == Count - 1, true);
		Previous = Next;
	}
}

void AArenaCombatEffect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float T = FMath::Clamp(Age / Duration, 0.0f, 1.0f);
	if (bBeam)
	{
		if (Slot == 6 && (!BeamSource.IsValid() || BeamSource->IsDead())) { Destroy(); return; }
		UpdateBeamGeometry();
	}
	else
	{
		Core->SetWorldScale3D(FVector(BurstRadius * (0.15f + 0.85f * T) / 50.0f));
		for (int32 i = 0; i < SparkDirections.Num(); ++i)
		{
			const FVector Offset = SparkDirections[i] * BurstRadius * T * 2.0f + FVector(0, 0, -60 * T * T);
			const float Scale = FMath::Max(0.003f, BurstRadius * 0.0015f * (1.0f - T));
			Pieces->UpdateInstanceTransform(i, FTransform(FQuat::Identity, GetActorLocation() + Offset, FVector(Scale)),
				true, i == SparkDirections.Num() - 1, true);
		}
	}
	if (DynamicMaterial)
	{
		const float Fade = Slot == 6 ? 1.0f - FMath::Max(0.0f, T - 0.7f) / 0.3f : FMath::Square(1.0f - T);
		DynamicMaterial->SetScalarParameterValue(TEXT("Fade"), Fade);
	}
}
