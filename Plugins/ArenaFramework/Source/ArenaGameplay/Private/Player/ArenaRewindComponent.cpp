// ArenaFramework
#include "Player/ArenaRewindComponent.h"
#include "Player/ArenaCharacter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

UArenaRewindComponent::UArenaRewindComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 1.0f / 60.0f;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
    SetIsReplicatedByDefault(false);
}
void UArenaRewindComponent::BeginPlay()
{
    Super::BeginPlay();
    SetComponentTickEnabled(GetOwner()->HasAuthority());
    if (const AArenaCharacter* C = Cast<AArenaCharacter>(GetOwner()))
        AddTickPrerequisiteComponent(C->GetCharacterMovement());
}
void UArenaRewindComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const AArenaCharacter* C = Cast<AArenaCharacter>(GetOwner());
    if (!C || C->IsDead()) { History.Reset(); return; }
    FArenaRewindPose P;
    P.Time = GetWorld()->GetTimeSeconds();
    P.Center = C->GetActorLocation();
    P.Radius = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
    P.HalfHeight = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (!History.IsEmpty())
    {
        const double Gap = P.Time - History.Last().Time;
        // Discard teleports / stalls; never interpolate a hittable trail through a wall.
        if (Gap <= 0 || Gap > 0.1 || FVector::Dist(P.Center, History.Last().Center) > FMath::Max(250.0, C->GetVelocity().Size() * Gap * 2.0 + 50.0))
            History.Reset();
    }
    History.Add(P);
    while (History.Num() > 2 && History[1].Time < P.Time - MaxRewindSeconds - 0.05)
        History.RemoveAt(0, 1, EAllowShrinking::No);
}
bool UArenaRewindComponent::Sample(const TArray<FArenaRewindPose>& Poses, double Time, FArenaRewindPose& Out)
{
    if (Poses.IsEmpty() || !FMath::IsFinite(Time) || Time < Poses[0].Time) return false;
    if (Time >= Poses.Last().Time) { Out = Poses.Last(); return Time - Out.Time <= 0.1; }
    for (int32 I = 1; I < Poses.Num(); ++I)
    {
        if (Time > Poses[I].Time) continue;
        const auto& A = Poses[I - 1]; const auto& B = Poses[I];
        const double Span = B.Time - A.Time;
        if (Span <= 0 || Span > 0.1) return false;
        const float Alpha = float((Time - A.Time) / Span);
        Out.Time = Time;
        Out.Center = FMath::Lerp(A.Center, B.Center, Alpha);
        Out.Radius = FMath::Lerp(A.Radius, B.Radius, Alpha);
        Out.HalfHeight = FMath::Lerp(A.HalfHeight, B.HalfHeight, Alpha);
        return true;
    }
    return false;
}
bool UArenaRewindComponent::GetPose(double Time, FArenaRewindPose& Out) const
{
    return Sample(History, Time, Out);
}
bool UArenaRewindComponent::IntersectCapsule(const FVector& Start, const FVector& Dir, float Range,
    const FArenaRewindPose& P, float& Distance, FVector& Normal)
{
    if (Start.ContainsNaN() || Dir.ContainsNaN() || Range <= 0 || P.Radius <= 0) return false;
    const double H = FMath::Max(0.0f, P.HalfHeight - P.Radius);
    const FVector Relative = Start - P.Center;
    const FVector AxisPoint(0, 0, FMath::Clamp(Relative.Z, -H, H));
    if ((Relative - AxisPoint).SizeSquared() <= FMath::Square(P.Radius))
    { Distance = 0; Normal = -Dir; return true; }
    double Best = Range + 1.0;
    auto Root = [&](double A, double B, double C, bool Cylinder)
    {
        if (A < 1e-12) return;
        const double Disc = B * B - 4 * A * C;
        if (Disc < 0) return;
        const double S = FMath::Sqrt(Disc);
        for (double T : {(-B - S) / (2 * A), (-B + S) / (2 * A)})
            if (T >= 0 && T <= Range && T < Best && (!Cylinder || FMath::Abs(Relative.Z + Dir.Z * T) <= H)) Best = T;
    };
    Root(Dir.X * Dir.X + Dir.Y * Dir.Y, 2 * (Relative.X * Dir.X + Relative.Y * Dir.Y),
        Relative.X * Relative.X + Relative.Y * Relative.Y - FMath::Square(P.Radius), true);
    for (double Z : {-H, H})
    {
        const FVector V = Relative - FVector(0, 0, Z);
        Root(Dir.SizeSquared(), 2 * FVector::DotProduct(V, Dir), V.SizeSquared() - FMath::Square(P.Radius), false);
    }
    if (Best > Range) return false;
    Distance = float(Best);
    const FVector Hit = Relative + Dir * Best;
    Normal = (Hit - FVector(0, 0, FMath::Clamp(Hit.Z, -H, H))).GetSafeNormal();
    return true;
}
