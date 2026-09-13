// ArenaFramework

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Kit/ArenaJumpPad.h"

// AArenaJumpPad::SolveLaunchVelocity computes the initial velocity that places a
// character's ballistic arc apex exactly at a target point. The math is subtle:
// it derives time from vertical displacement, then derives horizontal speed from
// horizontal distance / time, then sets Z velocity to Gravity * Time. These tests
// guard the algebra so map designers don't get silently broken jump pads.

static const EAutomationTestFlags kArenaJumpPadTestFlags =
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaJumpPadFlatApexTest,
	"ArenaFramework.Kit.JumpPad.FlatApex", kArenaJumpPadTestFlags)
bool FArenaJumpPadFlatApexTest::RunTest(const FString&)
{
	const FVector Start(0.0, 0.0, 0.0);
	const FVector Apex(1000.0, 0.0, 0.0);
	const float Gravity = 1000.0f;

	const FVector Launch = AArenaJumpPad::SolveLaunchVelocity(Start, Apex, Gravity);

	// Height clamped to 1, so time = sqrt(2 * 1 / 1000) ~= 0.0447s.
	// Horizontal speed = 1000 / time ~= 22361 uu/s.
	// Z speed = Gravity * time ~= 44.7 uu/s.
	TestTrue(TEXT("Horizontal X is positive"), Launch.X > 0.0);
	TestTrue(TEXT("Horizontal Y is zero"), FMath::IsNearlyZero(Launch.Y));
	TestTrue(TEXT("Z is positive (upward launch)"), Launch.Z > 0.0);

	if (Launch.X <= 0.0)
	{
		AddError(FString::Printf(
			TEXT("Expected positive horizontal speed for a flat apex, got X=%.1f. Check that Horizontal = (Apex - Start) / Time uses the un-clamped horizontal distance."),
			Launch.X));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaJumpPadRaisedApexTest,
	"ArenaFramework.Kit.JumpPad.RaisedApex", kArenaJumpPadTestFlags)
bool FArenaJumpPadRaisedApexTest::RunTest(const FString&)
{
	const FVector Start(0.0, 0.0, 0.0);
	const FVector Apex(0.0, 0.0, 500.0);
	const float Gravity = 1000.0f;

	const FVector Launch = AArenaJumpPad::SolveLaunchVelocity(Start, Apex, Gravity);

	// Vertical only: horizontal components zero, Z = Gravity * sqrt(2 * 500 / 1000) ~= 1000.
	TestTrue(TEXT("Horizontal X is zero"), FMath::IsNearlyZero(Launch.X));
	TestTrue(TEXT("Horizontal Y is zero"), FMath::IsNearlyZero(Launch.Y));
	TestEqual(TEXT("Z launch equals expected vertical velocity"), Launch.Z, 1000.0, 1.0);

	if (!FMath::IsNearlyZero(Launch.X) || !FMath::IsNearlyZero(Launch.Y))
	{
		AddError(TEXT("A purely vertical apex produced non-zero horizontal velocity. Ensure Horizontal.Z is zeroed before dividing by time."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaJumpPadGravityScalingTest,
	"ArenaFramework.Kit.JumpPad.GravityScaling", kArenaJumpPadTestFlags)
bool FArenaJumpPadGravityScalingTest::RunTest(const FString&)
{
	const FVector Start(0.0, 0.0, 0.0);
	const FVector Apex(1000.0, 0.0, 100.0);

	const FVector LaunchLowG  = AArenaJumpPad::SolveLaunchVelocity(Start, Apex, 500.0f);
	const FVector LaunchHighG = AArenaJumpPad::SolveLaunchVelocity(Start, Apex, 2000.0f);

	// Stronger gravity -> shorter time to apex -> higher horizontal speed.
	TestTrue(TEXT("High gravity increases horizontal speed"), LaunchHighG.X > LaunchLowG.X);
	// Stronger gravity -> higher Z launch speed to reach the same apex.
	TestTrue(TEXT("High gravity increases Z launch speed"), LaunchHighG.Z > LaunchLowG.Z);

	if (LaunchHighG.X <= LaunchLowG.X)
	{
		AddError(TEXT("Higher gravity did not increase horizontal speed. Verify Time is divided by sqrt(Gravity), not multiplied."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaJumpPadBelowApexClampedTest,
	"ArenaFramework.Kit.JumpPad.BelowApexClamped", kArenaJumpPadTestFlags)
bool FArenaJumpPadBelowApexClampedTest::RunTest(const FString&)
{
	const FVector Start(0.0, 0.0, 100.0);
	const FVector Apex(0.0, 0.0, 50.0); // Apex below start
	const float Gravity = 1000.0f;

	const FVector Launch = AArenaJumpPad::SolveLaunchVelocity(Start, Apex, Gravity);

	// Height is clamped to a minimum of 1.0f, so we still launch upward even when the
	// apex is below the pad. Without the clamp, sqrt of a negative would be NaN.
	TestFalse(TEXT("Z launch is real (not NaN)"), FMath::IsNaN(Launch.Z));
	TestTrue(TEXT("Z launch is positive"), Launch.Z > 0.0);

	if (FMath::IsNaN(Launch.Z))
	{
		AddError(TEXT("Launch.Z is NaN when the apex is below the start. Height must be clamped to at least 1.0f before sqrt."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaJumpPadZeroGravityClampedTest,
	"ArenaFramework.Kit.JumpPad.ZeroGravityClamped", kArenaJumpPadTestFlags)
bool FArenaJumpPadZeroGravityClampedTest::RunTest(const FString&)
{
	const FVector Start(0.0, 0.0, 0.0);
	const FVector Apex(100.0, 0.0, 100.0);

	const FVector Launch = AArenaJumpPad::SolveLaunchVelocity(Start, Apex, 0.0f);

	// Gravity is clamped to 1.0f to avoid division by zero inside sqrt.
	TestFalse(TEXT("Launch is real with zero gravity"),
		FMath::IsNaN(Launch.X) || FMath::IsNaN(Launch.Y) || FMath::IsNaN(Launch.Z));

	if (FMath::IsNaN(Launch.X) || FMath::IsNaN(Launch.Y) || FMath::IsNaN(Launch.Z))
	{
		AddError(TEXT("Launch velocity contains NaN with zero gravity. Gravity must be clamped to a positive value before division."));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
