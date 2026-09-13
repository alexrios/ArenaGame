// ArenaFramework
#include "Training/ArenaTrainingTarget.h"
#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Attributes/ArenaHealthSet.h"
#include "Attributes/ArenaCombatSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/ArenaPlayerModelData.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Modes/ArenaTrainingGameMode.h"
#include "Player/ArenaMD3BodyComponent.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AArenaTrainingTarget::AArenaTrainingTarget(const FObjectInitializer& ObjectInitializer):Super(ObjectInitializer)
{
 bReplicates=false; AutoPossessAI=EAutoPossessAI::Disabled;
 WeaponComponent->DefaultWeapons.Reset();
 TargetAbilitySystem=CreateDefaultSubobject<UArenaAbilitySystemComponent>(TEXT("TargetAbilitySystem"));
 TargetHealth=CreateDefaultSubobject<UArenaHealthSet>(TEXT("TargetHealth"));
 TargetCombat=CreateDefaultSubobject<UArenaCombatSet>(TEXT("TargetCombat"));
 StatusText=CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
 StatusText->SetupAttachment(GetCapsuleComponent());
 StatusText->SetRelativeLocation(FVector(0,0,130));
 StatusText->SetHorizontalAlignment(EHTA_Center);
 StatusText->SetVerticalAlignment(EVRTA_TextCenter);
 StatusText->SetWorldSize(22.f);
 StatusText->SetTextRenderColor(FColor(125,225,240));
 StatusText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 StatusText->SetCastShadow(false);
}
UAbilitySystemComponent* AArenaTrainingTarget::GetAbilitySystemComponent() const { return TargetAbilitySystem; }
void AArenaTrainingTarget::BeginPlay()
{
 Super::BeginPlay();
 HomeLocation=GetActorLocation();
 TargetAbilitySystem->InitAbilityActorInfo(this,this);
 TargetHealth->OnDamageTaken.AddUObject(this,&AArenaTrainingTarget::OnTargetDamaged);
 TargetHealth->OnOutOfHealth.AddUObject(this,&AArenaTrainingTarget::OnTargetDestroyed);
 // Real character collision and animations, but no AI, navigation or attack input.
 GetCharacterMovement()->SetComponentTickEnabled(false);
 MD3BodyComponent->SetRelativeTransform(GetMesh()->GetRelativeTransform().Inverse());
 MD3BodyComponent->SetModel(UArenaPlayerModelData::LoadForModel(ModelName));
 MD3BodyComponent->SetTeamId(1);
 MD3BodyComponent->SetFirstPersonHidden(false);
 GetMesh()->SetVisibility(false);
 ResetTarget();
}
void AArenaTrainingTarget::Tick(float DeltaSeconds)
{
 // The base character's actor tick is a corpse simulation; targets stay on their track.
 if (bDead) return;
 const float Omega=2.f*PI/FMath::Max(1.f,TrackPeriod);
 const float Phase=GetWorld()->GetTimeSeconds()*Omega;
 SetActorLocation(HomeLocation+TrackOffset*FMath::Sin(Phase));
 GetCharacterMovement()->Velocity=TrackOffset*(Omega*FMath::Cos(Phase));
}
float AArenaTrainingTarget::GetTargetHealth() const { return TargetHealth->GetHealth(); }
void AArenaTrainingTarget::ResetTarget()
{
 if (!HasAuthority()) return;
 GetWorldTimerManager().ClearTimer(ResetTimer);
 bDead=false;
 TargetHealth->ResetSpawnState();
 TargetAbilitySystem->SetNumericAttributeBase(UArenaHealthSet::GetHealthAttribute(),100.f);
 TargetAbilitySystem->SetNumericAttributeBase(UArenaHealthSet::GetArmorAttribute(),0.f);
 GetCharacterMovement()->StopMovementImmediately();
 SetActorLocation(HomeLocation);
 SetActorHiddenInGame(false); SetActorEnableCollision(true);
 SetActorTickEnabled(!TrackOffset.IsNearlyZero());
 ++ResetCount; UpdateStatus();
}
void AArenaTrainingTarget::OnTargetDamaged(AActor* EffectInstigator,float Damage)
{
 if (bDead) return;
 DamageReceived+=Damage;
 HandleDamageTaken(EffectInstigator,Damage);
 MD3BodyComponent->NotifyPain(GetTargetHealth()/100.f);
 if (auto* Mode=GetWorld()->GetAuthGameMode<AArenaTrainingGameMode>()) Mode->RecordDamage(Damage);
 UpdateStatus();
}
void AArenaTrainingTarget::OnTargetDestroyed(AActor* EffectInstigator,AActor* Causer,const FGameplayEffectSpec& Spec)
{
 if (bDead) return;
 bDead=true; SetActorEnableCollision(false); SetActorHiddenInGame(true); SetActorTickEnabled(false);
 if (auto* Mode=GetWorld()->GetAuthGameMode<AArenaTrainingGameMode>()) Mode->RecordTargetDestroyed();
 GetWorldTimerManager().SetTimer(ResetTimer,this,&AArenaTrainingTarget::ResetTarget,2.f,false);
 UE_LOG(LogTemp,Display,TEXT("[ArenaTraining] target cleared: %s; resets in 2 seconds"),*TargetName);
}
void AArenaTrainingTarget::UpdateStatus()
{
 StatusText->SetText(FText::FromString(FString::Printf(TEXT("%s  |  %d HP"),*TargetName,FMath::CeilToInt(GetTargetHealth()))));
 StatusText->SetTextRenderColor(GetTargetHealth()<35.f ? FColor(255,145,65) : FColor(125,225,240));
}
