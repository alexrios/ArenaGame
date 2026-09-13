// ArenaFramework - development-only deterministic presentation benchmark.
#include "HAL/IConsoleManager.h"
#if !UE_BUILD_SHIPPING
#include "Player/ArenaCharacter.h"
#include "Player/ArenaMD3BodyComponent.h"
#include "Data/ArenaPlayerModelData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
namespace
{
FAutoConsoleCommandWithWorldAndArgs RosterBenchmark(TEXT("Arena.Benchmark.Roster"),
 TEXT("Development standalone only: displays all 11 models in red/blue, running in place, with a fixed camera. Use L_TestRange with bots=0."),
 FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
 {
  if (!World || !World->IsGameWorld() || World->GetNetMode()!=NM_Standalone) return;
  APlayerController* PC=UGameplayStatics::GetPlayerController(World,0);
  if (!PC) return;
  static const FName Tag(TEXT("ArenaRosterBenchmark"));
  for (TActorIterator<AActor> It(World);It;++It) if (It->ActorHasTag(Tag)) It->Destroy();
  if (APawn* Player=PC->GetPawn())
  {
   Player->SetActorHiddenInGame(true);Player->SetActorEnableCollision(false);
   if (auto* Move=Player->FindComponentByClass<UCharacterMovementComponent>()) Move->DisableMovement();
  }
  FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  const TCHAR* Models[]={TEXT("sarge"),TEXT("angelyss"),TEXT("major"),TEXT("gargoyle"),TEXT("kyonshi"),TEXT("liz"),TEXT("neko"),TEXT("beret"),TEXT("assassin"),TEXT("smarine"),TEXT("sorceress")};
  UStaticMesh* Weapon=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Arena/OA/Weapons/SM_W_Machinegun.SM_W_Machinegun"));
  int32 Count=0, NativeCount=0;
  for (int32 Team=0;Team<2;++Team) for (int32 Index=0;Index<UE_ARRAY_COUNT(Models);++Index)
  {
   auto* Model=UArenaPlayerModelData::LoadForModel(Models[Index]);
   if (!Model) continue;
   auto* Pawn=World->SpawnActor<AArenaCharacter>(FVector(400+Team*500,(Index-5)*220,88),FRotator(0,180,0),Params);
   if (!Pawn) continue;
   Pawn->Tags.Add(Tag);Pawn->SetReplicates(false);Pawn->SetActorEnableCollision(false);
   auto* Move=Pawn->GetCharacterMovement();Move->SetComponentTickEnabled(false);
   Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(-1000,0,0);
   auto* Body=Pawn->FindComponentByClass<UArenaMD3BodyComponent>();
   Body->SetRelativeTransform(Pawn->GetMesh()->GetRelativeTransform().Inverse());
   Body->SetModel(Model);Body->SetTeamId(Team);Body->SetFirstPersonHidden(false);
   Pawn->GetMesh()->SetVisibility(false);
   TArray<USkeletalMeshComponent*> Bodies;Pawn->GetComponents(Bodies);
   for (auto* Mesh:Bodies) if (Mesh->GetFName()==TEXT("ArenaRig") && Mesh->GetSkeletalMeshAsset()) ++NativeCount;
   TArray<UStaticMeshComponent*> Components;Pawn->GetComponents(Components);
   for (auto* Component:Components) if (Component->GetFName()==TEXT("ThirdPersonWeaponMesh"))
   {
    Component->SetStaticMesh(Weapon);Component->SetOwnerNoSee(false);
    Component->AttachToComponent(Body->GetWeaponAttach(),FAttachmentTransformRules::SnapToTargetIncludingScale);
   }
   ++Count;
  }
  auto* Camera=World->SpawnActor<ACameraActor>(FVector(-1900,0,850),FRotator(-16,0,0),Params);
  if (!Camera) return;
  Camera->Tags.Add(Tag);Camera->GetCameraComponent()->SetFieldOfView(66.f);PC->SetViewTarget(Camera);
  UE_LOG(LogTemp,Display,TEXT("[ArenaRoster] characters=%d native=%d active_native=%d camera=fixed run_speed=1000"),Count,IConsoleManager::Get().FindConsoleVariable(TEXT("Arena.Visual.NativeRig"))->GetInt(),NativeCount);
 }));
}
#endif
