// ArenaFramework
#include "Player/ArenaRewindComponent.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRewindTest, "Arena.Network.RewindGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaRewindTest::RunTest(const FString& Parameters)
{
    FArenaRewindPose P; P.Center = FVector(100,0,0); P.Radius = 10; P.HalfHeight = 30;
    float D = -1; FVector N;
    TestTrue(TEXT("horizontal capsule hit"), UArenaRewindComponent::IntersectCapsule(FVector::ZeroVector, FVector::ForwardVector, 200, P, D, N));
    TestEqual(TEXT("entry is on capsule surface"), D, 90.0f);
    TestFalse(TEXT("nearer wall blocks historical target"), UArenaRewindComponent::IntersectCapsule(FVector::ZeroVector, FVector::ForwardVector, 80, P, D, N));
    TestFalse(TEXT("ray outside radius misses"), UArenaRewindComponent::IntersectCapsule(FVector(0,11,0), FVector::ForwardVector, 200, P, D, N));
    TestTrue(TEXT("vertical ray hits cap"), UArenaRewindComponent::IntersectCapsule(FVector(100,0,100), -FVector::UpVector, 200, P, D, N));
    TestEqual(TEXT("cap entry"), D, 70.0f);
    TestTrue(TEXT("inside capsule starts at zero"), UArenaRewindComponent::IntersectCapsule(P.Center, FVector::ForwardVector, 200, P, D, N));
    TestEqual(TEXT("inside distance"), D, 0.0f);
    P.Time = 10;
    FArenaRewindPose B = P; B.Time = 10.05; B.Center.Y = 100;
    FArenaRewindPose Out;
    TestTrue(TEXT("history interpolates moving target"), UArenaRewindComponent::Sample({P,B}, 10.025, Out));
    TestTrue(TEXT("halfway center"), Out.Center.Equals(FVector(100,50,0), 0.001));
    TestFalse(TEXT("no hit before target existed"), UArenaRewindComponent::Sample({P,B}, 9.9, Out));
    TestFalse(TEXT("stale history rejected"), UArenaRewindComponent::Sample({P,B}, 10.3, Out));
    B.Time = 11;
    TestFalse(TEXT("cannot interpolate across a stall"), UArenaRewindComponent::Sample({P,B}, 10.5, Out));
    return true;
}
#endif
