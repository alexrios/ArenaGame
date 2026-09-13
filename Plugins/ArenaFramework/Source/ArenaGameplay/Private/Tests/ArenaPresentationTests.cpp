// ArenaFramework
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Data/ArenaRuntimeAssetManifest.h"
#include "Data/ArenaPlayerModelData.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Weapons/ArenaWeaponDefaults.h"
#include "System/ArenaPresentationSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPresentationCoverage, "Arena.Assets.PresentationCoverage",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaPresentationCoverage::RunTest(const FString& Parameters)
{
 const auto* Manifest = LoadObject<UArenaRuntimeAssetManifest>(nullptr, UArenaPresentationSubsystem::ManifestPath());
 if (!TestNotNull(TEXT("Generated runtime manifest is installed"), Manifest)) return false;
 TSet<FSoftObjectPath> Common, Native, Legacy;
 auto Collect = [this](const TArray<TSoftObjectPtr<UObject>>& Assets, TSet<FSoftObjectPath>& Paths)
 {
  for (const auto& Asset : Assets)
  {
   TestFalse(TEXT("No null manifest entries"), Asset.IsNull());
   TestFalse(TEXT("No duplicate manifest entries"), Paths.Contains(Asset.ToSoftObjectPath()));
   Paths.Add(Asset.ToSoftObjectPath());
  }
 };
 Collect(Manifest->CommonAssets, Common);
 Collect(Manifest->NativeAssets, Native);
 Collect(Manifest->LegacyAssets, Legacy);
 const TSubclassOf<UArenaWeaponDefinition> Weapons[] = {
  UArenaWD_Gauntlet::StaticClass(), UArenaWD_Machinegun::StaticClass(), UArenaWD_Shotgun::StaticClass(),
  UArenaWD_GrenadeLauncher::StaticClass(), UArenaWD_RocketLauncher::StaticClass(), UArenaWD_LightningGun::StaticClass(),
  UArenaWD_Railgun::StaticClass(), UArenaWD_PlasmaGun::StaticClass()};
 auto Covered = [this](const TSet<FSoftObjectPath>& Paths, const FSoftObjectPath& Path)
 {
  if (!Path.IsNull()) TestTrue(FString::Printf(TEXT("Declared dependency %s"), *Path.ToString()), Paths.Contains(Path));
 };
 for (auto Class : Weapons)
 {
  const auto* Weapon = Class->GetDefaultObject<UArenaWeaponDefinition>();
  for (const FSoftObjectPath& Path : {Weapon->WorldMesh.ToSoftObjectPath(), Weapon->ViewMesh.ToSoftObjectPath(),
   Weapon->MuzzleFlashMesh.ToSoftObjectPath(), Weapon->BarrelMesh.ToSoftObjectPath(),
   Weapon->ProjectileMesh.ToSoftObjectPath(), Weapon->Icon.ToSoftObjectPath(),
   Weapon->FireSound.ToSoftObjectPath(), Weapon->ExplosionSound.ToSoftObjectPath()}) Covered(Common, Path);
 }
 for (int32 Index=0;Index<10;++Index)
 {
  const TCHAR Letter=TCHAR('A'+Index);
  Covered(Common,FSoftObjectPath(FString::Printf(TEXT("/Game/Arena/OA/UI/Crosshairs/T_Crosshair_%c.T_Crosshair_%c"),Letter,Letter)));
 }
 int32 Models = 0;
 for (const auto& Asset : Manifest->CommonAssets)
 {
  const auto* Model = Cast<UArenaPlayerModelData>(Asset.LoadSynchronous());
  if (!Model) continue;
  ++Models;
  Covered(Native, Model->RiggedMesh.ToSoftObjectPath());
  Covered(Native, Model->LowerBoneAnimation.ToSoftObjectPath());
  Covered(Native, Model->UpperBoneAnimation.ToSoftObjectPath());
  Covered(Legacy, Model->LowerMesh.ToSoftObjectPath());
  Covered(Legacy, Model->UpperMesh.ToSoftObjectPath());
  Covered(Legacy, Model->HeadMesh.ToSoftObjectPath());
  Covered(Common, Model->Icon.ToSoftObjectPath());
 }
 TestEqual(TEXT("All supported character models are covered"), Models, 11);
 return true;
}
#endif
