// ArenaFramework
#include "System/ArenaPresentationSubsystem.h"
#include "Data/ArenaRuntimeAssetManifest.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StreamableManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "ShaderPipelineCache.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "UObject/UObjectGlobals.h"

const TCHAR* UArenaPresentationSubsystem::ManifestPath()
{
 return TEXT("/Game/Arena/Runtime/DA_RuntimePresentation.DA_RuntimePresentation");
}
void UArenaPresentationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
 Super::Initialize(Collection);
 if (IsRunningDedicatedServer() || IsRunningCommandlet())
 {
  bReady = true;
  return;
 }
 FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &ThisClass::BeforeLoadMap);
 FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::AfterLoadMap);
 BeginPreparation();
}
void UArenaPresentationSubsystem::Deinitialize()
{
 FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);
 FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
 if (AssetsHandle) AssetsHandle->CancelHandle();
 if (ManifestHandle) ManifestHandle->CancelHandle();
 AssetsHandle.Reset();
 ManifestHandle.Reset();
 RequestedAssets.Reset();
 Super::Deinitialize();
}
void UArenaPresentationSubsystem::BeginPreparation()
{
 PreparationStarted = FPlatformTime::Seconds();
 TRACE_BOOKMARK(TEXT("Arena.Presentation.Prepare"));
 ManifestHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
  FSoftObjectPath(ManifestPath()), FStreamableDelegate::CreateUObject(this, &ThisClass::ManifestLoaded),
  FStreamableManager::AsyncLoadHighPriority);
 if (!ManifestHandle) Fail(TEXT("runtime manifest request failed"));
}
void UArenaPresentationSubsystem::ManifestLoaded()
{
 if (bAssetsRequested || bFailed) return;
 const auto* Manifest = Cast<UArenaRuntimeAssetManifest>(FSoftObjectPath(ManifestPath()).ResolveObject());
 if (!Manifest) { Fail(TEXT("runtime manifest missing; run PrepareArenaRuntimeAssets.py")); return; }
 bAssetsRequested = true;
 const auto Add = [this](const TArray<TSoftObjectPtr<UObject>>& Assets)
 {
  for (const auto& Asset : Assets)
   if (!Asset.IsNull()) RequestedAssets.AddUnique(Asset.ToSoftObjectPath());
 };
 Add(Manifest->CommonAssets);
 const IConsoleVariable* NativeRig = IConsoleManager::Get().FindConsoleVariable(TEXT("Arena.Visual.NativeRig"));
 Add(!NativeRig || NativeRig->GetInt() != 0 ? Manifest->NativeAssets : Manifest->LegacyAssets);
 if (RequestedAssets.IsEmpty()) { Fail(TEXT("runtime manifest is empty")); return; }
 AssetsHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
  RequestedAssets, FStreamableDelegate::CreateUObject(this, &ThisClass::AssetsLoaded),
  FStreamableManager::AsyncLoadHighPriority);
 if (!AssetsHandle) Fail(TEXT("presentation asset request failed"));
}
int32 UArenaPresentationSubsystem::ValidateResidency() const
{
 int32 Missing = 0;
 for (const FSoftObjectPath& Asset : RequestedAssets)
 {
  if (!Asset.ResolveObject())
  {
   ++Missing;
   UE_LOG(LogTemp, Warning, TEXT("[ArenaAssets] missing resident asset: %s"), *Asset.ToString());
  }
 }
 return Missing;
}
void UArenaPresentationSubsystem::AssetsLoaded()
{
 if (bReady || bFailed) return;
 if (ValidateResidency() != 0) { Fail(TEXT("presentation assets missing from cook")); return; }
 bReady = true;
 const double Milliseconds = (FPlatformTime::Seconds() - PreparationStarted) * 1000.0;
 UE_LOG(LogTemp, Display, TEXT("[ArenaAssets] ready assets=%d elapsed_ms=%.3f"), RequestedAssets.Num(), Milliseconds);
 TRACE_BOOKMARK(TEXT("Arena.Presentation.Ready assets=%d"), RequestedAssets.Num());
}
void UArenaPresentationSubsystem::Fail(const TCHAR* Reason)
{
 bFailed = true;
 UE_LOG(LogTemp, Error, TEXT("[ArenaAssets] preparation failed: %s"), Reason);
 // Preserve the existing per-resource fallbacks; never deadlock travel on missing content.
}
void UArenaPresentationSubsystem::BeforeLoadMap(const FWorldContext& Context, const FString& MapName)
{
 if (Context.OwningGameInstance != GetGameInstance()) return;
 MapLoadStarted = FPlatformTime::Seconds();
 TRACE_BOOKMARK(TEXT("Arena.Map.LoadBegin %s"), *MapName);
 if (MapName.Contains(TEXT("L_MainMenu")) || bReady || bFailed) return;
 TRACE_CPUPROFILER_EVENT_SCOPE(ArenaPresentation_LoadingFence);
 // Direct launches/join/restart also use this path. No per-shot or per-tick wait.
 if (ManifestHandle && !ManifestHandle->HasLoadCompleted()) ManifestHandle->WaitUntilComplete();
 ManifestLoaded(); // Streamable completion delegates may be deferred by one frame.
 if (AssetsHandle && !AssetsHandle->HasLoadCompleted()) AssetsHandle->WaitUntilComplete();
 if (AssetsHandle && AssetsHandle->HasLoadCompleted()) AssetsLoaded();
}
void UArenaPresentationSubsystem::AfterLoadMap(UWorld* World)
{
 if (!World || World->GetGameInstance() != GetGameInstance()) return;
 UE_LOG(LogTemp, Display, TEXT("[ArenaLoad] world_ready map=%s elapsed_ms=%.3f presentation_ready=%d pending_psos=%u"),
  *World->GetName(), MapLoadStarted > 0 ? (FPlatformTime::Seconds()-MapLoadStarted)*1000.0 : 0.0, bReady, FShaderPipelineCache::NumPrecompilesRemaining());
 TRACE_BOOKMARK(TEXT("Arena.Map.WorldReady %s"), *World->GetName());
}
#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GValidateArenaPresentation(
 TEXT("Arena.Assets.Validate"), TEXT("Checks that session presentation assets survived loading and GC."),
 FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
 {
  auto* Subsystem = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UArenaPresentationSubsystem>() : nullptr;
  if (Subsystem) UE_LOG(LogTemp, Display, TEXT("[ArenaAssets] validation ready=%d failed=%d missing=%d"),
   Subsystem->IsReady(), Subsystem->HasFailed(), Subsystem->ValidateResidency());
 }));
#endif
