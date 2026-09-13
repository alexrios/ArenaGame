// ArenaFramework
#include "Modes/ArenaTrainingGameMode.h"
#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Attributes/ArenaHealthSet.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponDefaults.h"
#include "TimerManager.h"

void AArenaTrainingGameMode::OpenTraining(UObject* WorldContextObject)
{
 UGameplayStatics::OpenLevel(WorldContextObject, TEXT("/Game/Arena/Maps/L_TrainingCenter"), true,
  TEXT("game=/Script/ArenaGameplay.ArenaTrainingGameMode?bots=0?warmup=0?fraglimit=0?timelimit=0"));
}
void AArenaTrainingGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
 Super::InitGame(MapName, Options, ErrorMessage);
 FragLimit=0; TimeLimitSeconds=0; WarmupSeconds=0; RespawnDelay=1.0f;
 // Also covers direct editor Play: the bot subsystem reads the world's URL.
 GetWorld()->URL.AddOption(TEXT("bots=0"));
}
void AArenaTrainingGameMode::StartPlay()
{
 Super::StartPlay();
 GetWorldTimerManager().SetTimer(SuppliesTimer, this, &AArenaTrainingGameMode::RefillSupplies, .25f, true);
 RefillSupplies();
 UE_LOG(LogTemp, Display, TEXT("[ArenaTraining] ready: solo, eight weapons, automatic supplies, no limits"));
}
void AArenaTrainingGameMode::RestartPlayer(AController* NewPlayer)
{
 Super::RestartPlayer(NewPlayer);
 AArenaCharacter* Pawn=NewPlayer ? Cast<AArenaCharacter>(NewPlayer->GetPawn()) : nullptr;
 if (!Pawn || !NewPlayer->IsPlayerController()) return;
 auto* Weapons=Pawn->GetWeaponComponent();
 const TSubclassOf<UArenaWeaponDefinition> Loadout[]={UArenaWD_Gauntlet::StaticClass(),UArenaWD_Machinegun::StaticClass(),
  UArenaWD_Shotgun::StaticClass(),UArenaWD_GrenadeLauncher::StaticClass(),UArenaWD_RocketLauncher::StaticClass(),
  UArenaWD_LightningGun::StaticClass(),UArenaWD_Railgun::StaticClass(),UArenaWD_PlasmaGun::StaticClass()};
 for (auto Weapon:Loadout) Weapons->AddWeapon(Weapon, false);
 Weapons->EquipWeapon(UArenaWD_Machinegun::StaticClass());
 RefillSupplies();
}
void AArenaTrainingGameMode::RefillSupplies()
{
 for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
 {
  APlayerController* PC=It->Get();
  const AArenaCharacter* Pawn=PC ? Cast<AArenaCharacter>(PC->GetPawn()) : nullptr;
  AArenaPlayerState* PS=PC ? PC->GetPlayerState<AArenaPlayerState>() : nullptr;
  if (!Pawn || Pawn->IsDead() || !PS) continue;
  auto* ASC=PS->GetArenaAbilitySystemComponent();
  // Preserve self-damage/rocket-jump impulse; supplies recover between shots.
  if (PS->GetHealthSet()->GetHealth()<100.f) ASC->SetNumericAttributeBase(UArenaHealthSet::GetHealthAttribute(),100.f);
  for (auto Weapon:Pawn->GetWeaponComponent()->GetWeapons())
  {
   const auto* Def=Weapon->GetDefaultObject<UArenaWeaponDefinition>();
   if (Def->AmmoAttribute.IsValid() && ASC->GetNumericAttribute(Def->AmmoAttribute)<200.f)
    ASC->SetNumericAttributeBase(Def->AmmoAttribute,200.f);
  }
 }
}
void AArenaTrainingGameMode::RecordDamage(float Damage)
{
 TotalDamage+=FMath::Max(0.f,Damage);
}
void AArenaTrainingGameMode::RecordTargetDestroyed()
{
 ++TargetsDestroyed;
}
