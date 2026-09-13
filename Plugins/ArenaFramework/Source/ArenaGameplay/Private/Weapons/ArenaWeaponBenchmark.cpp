// ArenaFramework - exercise the real weapon ability for offline QA and PSO collection.
#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Player/ArenaCharacter.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Data/ArenaWeaponDefinition.h"
#include "ArenaGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Kismet/GameplayStatics.h"
#include "ProfilingDebugging/MiscTrace.h"

static FAutoConsoleCommandWithWorldAndArgs GWeaponProbe(TEXT("Arena.Benchmark.Weapon"),
 TEXT("Standalone training only. A slot (1..8) equips an owned weapon; 'fire' triggers its real ability after switch lockout."),
 FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
 {
  if (!World || World->GetNetMode()!=NM_Standalone || !World->GetName().Contains(TEXT("L_TrainingCenter")) || Args.Num()!=1) return;
  auto* Pawn=Cast<AArenaCharacter>(UGameplayStatics::GetPlayerPawn(World,0));
  auto* Weapons=Pawn ? Pawn->GetWeaponComponent() : nullptr;
  if (!Weapons) return;
  if (Args[0].Equals(TEXT("fire"),ESearchCase::IgnoreCase))
  {
   auto* ASC=Pawn->GetAbilitySystemComponent();
   if (!ASC || !Weapons->CanFire()) { UE_LOG(LogTemp,Error,TEXT("[ArenaWeaponProbe] fire blocked")); return; }
   auto* Aim=new FGameplayAbilityTargetData_LocationInfo();
   Aim->SourceLocation.LocationType=EGameplayAbilityTargetingLocationType::LiteralTransform;
   Aim->SourceLocation.LiteralTransform=FTransform(Pawn->GetBaseAimRotation());
   FGameplayEventData Event;Event.EventTag=ArenaGameplayTags::Ability_Weapon_Fire;Event.Instigator=Pawn;Event.TargetData.Add(Aim);
   const int32 Activated=ASC->HandleGameplayEvent(Event.EventTag,&Event);
   const int32 Slot=Weapons->GetCurrentWeapon() ? Weapons->GetCurrentWeapon()->WeaponSlot : 0;
   UE_LOG(LogTemp,Display,TEXT("[ArenaWeaponProbe] fire slot=%d activated=%d"),Slot,Activated);
   TRACE_BOOKMARK(TEXT("Arena.Weapon.FirstUse slot=%d"),Slot);
   return;
  }
  const int32 Slot=FCString::Atoi(*Args[0]);
  for (auto Weapon:Weapons->GetWeapons())
   if (Weapon->GetDefaultObject<UArenaWeaponDefinition>()->WeaponSlot==Slot)
   {
    Weapons->EquipWeapon(Weapon);
    UE_LOG(LogTemp,Display,TEXT("[ArenaWeaponProbe] equipped slot=%d"),Slot);
    return;
   }
  UE_LOG(LogTemp,Error,TEXT("[ArenaWeaponProbe] unknown or unavailable slot=%d"),Slot);
 }));
#endif
