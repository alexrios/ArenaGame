// ArenaFramework
#pragma once
#include "Subsystems/GameInstanceSubsystem.h"
#include "ArenaPresentationSubsystem.generated.h"

struct FStreamableHandle;
struct FWorldContext;

/** Prefetch in the menu, retain for this game instance, and fence only inside map loading. */
UCLASS()
class ARENACORE_API UArenaPresentationSubsystem : public UGameInstanceSubsystem
{
 GENERATED_BODY()
public:
 virtual void Initialize(FSubsystemCollectionBase& Collection) override;
 virtual void Deinitialize() override;
 bool IsReady() const { return bReady; }
 bool HasFailed() const { return bFailed; }
 int32 ValidateResidency() const;
 static const TCHAR* ManifestPath();
private:
 void BeginPreparation();
 void ManifestLoaded();
 void AssetsLoaded();
 void BeforeLoadMap(const FWorldContext& Context, const FString& MapName);
 void AfterLoadMap(UWorld* World);
 void Fail(const TCHAR* Reason);
 TSharedPtr<FStreamableHandle> ManifestHandle;
 TSharedPtr<FStreamableHandle> AssetsHandle;
 TArray<FSoftObjectPath> RequestedAssets;
 double PreparationStarted = 0;
 double MapLoadStarted = 0;
 bool bAssetsRequested = false;
 bool bReady = false;
 bool bFailed = false;
};
