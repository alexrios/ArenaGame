// ArenaFramework
#pragma once
#include "Components/ActorComponent.h"
#include "ArenaRewindComponent.generated.h"

struct FArenaRewindPose
{
    double Time = 0;
    FVector Center = FVector::ZeroVector;
    float Radius = 42;
    float HalfHeight = 88;
};

// Server-only capsule history. Hit tests never move actors or modify the physics scene.
UCLASS()
class ARENAGAMEPLAY_API UArenaRewindComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UArenaRewindComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
    bool GetPose(double Time, FArenaRewindPose& Out) const;
    static bool Sample(const TArray<FArenaRewindPose>& Poses, double Time, FArenaRewindPose& Out);
    static bool IntersectCapsule(const FVector& Start, const FVector& Direction, float Range,
        const FArenaRewindPose& Pose, float& Distance, FVector& Normal);
    static constexpr double MaxRewindSeconds = 0.2;
private:
    TArray<FArenaRewindPose> History;
};
