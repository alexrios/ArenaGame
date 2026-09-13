// ArenaFramework

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Abilities/ArenaDamageEffects.h"

// UArenaCombatStatics::ComputeKnockback encodes the Q3 knockback formula:
// velocity = normalized direction * 15.625 * min(damage, 200),
// lockout  = clamp(2 * min(damage, 200), 50, 200) / 1000.
// The constants are easy to change by mistake; these tests catch regressions
// and the error messages name the expected constant.

static const EAutomationTestFlags kArenaCombatTestFlags =
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCombatKnockbackVelocityTest,
	"ArenaFramework.Combat.Knockback.Velocity", kArenaCombatTestFlags)
bool FArenaCombatKnockbackVelocityTest::RunTest(const FString&)
{
	FVector Velocity;
	float Lockout;

	// 100 damage along X -> 100 * 15.625 = 1562.5 uu/s.
	UArenaCombatStatics::ComputeKnockback(FVector(1.0, 0.0, 0.0), 100.0f, Velocity, Lockout);
	TestEqual(TEXT("100 damage X velocity"), Velocity.X, 1562.5, 1e-4);
	TestTrue(TEXT("Velocity Y is zero"), FMath::IsNearlyZero(Velocity.Y));
	TestTrue(TEXT("Velocity Z is zero"), FMath::IsNearlyZero(Velocity.Z));

	// Non-normalized direction must be normalized before scaling.
	UArenaCombatStatics::ComputeKnockback(FVector(2.0, 0.0, 0.0), 100.0f, Velocity, Lockout);
	TestEqual(TEXT("Non-normalized direction still scales correctly"), Velocity.X, 1562.5, 1e-4);

	if (FMath::Abs(Velocity.X - 1562.5) > 1e-4)
	{
		AddError(FString::Printf(
			TEXT("Knockback velocity X was %.3f, expected 1562.5. The scalar constant should be 15.625."),
			Velocity.X));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCombatKnockbackCapTest,
	"ArenaFramework.Combat.Knockback.DamageCap", kArenaCombatTestFlags)
bool FArenaCombatKnockbackCapTest::RunTest(const FString&)
{
	FVector VelocityLow;
	float LockoutLow;
	UArenaCombatStatics::ComputeKnockback(FVector(1.0, 0.0, 0.0), 100.0f, VelocityLow, LockoutLow);

	FVector VelocityHigh;
	float LockoutHigh;
	UArenaCombatStatics::ComputeKnockback(FVector(1.0, 0.0, 0.0), 500.0f, VelocityHigh, LockoutHigh);

	// Damage is capped at 200, so high damage should be 2x low damage.
	TestEqual(TEXT("Damage beyond 200 is capped"), VelocityHigh.Size(), VelocityLow.Size() * 2.0, 1e-4);
	TestEqual(TEXT("500-damage velocity uses cap"), VelocityHigh.X, 200.0 * 15.625, 1e-4);

	if (FMath::Abs(VelocityHigh.X - 200.0 * 15.625) > 1e-4)
	{
		AddError(TEXT("Damage cap is not being applied. FMath::Min(Damage, 200.0f) must cap the knockback scalar."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCombatKnockbackLockoutTest,
	"ArenaFramework.Combat.Knockback.Lockout", kArenaCombatTestFlags)
bool FArenaCombatKnockbackLockoutTest::RunTest(const FString&)
{
	FVector Velocity;
	float Lockout;

	// Low damage: clamp lower bound 50 ms -> 0.05s.
	UArenaCombatStatics::ComputeKnockback(FVector::ForwardVector, 10.0f, Velocity, Lockout);
	TestEqual(TEXT("Low damage lockout floor"), Lockout, 0.05f, 1e-6f);

	// Mid damage: 2 * 100 = 200 ms -> 0.2s.
	UArenaCombatStatics::ComputeKnockback(FVector::ForwardVector, 100.0f, Velocity, Lockout);
	TestEqual(TEXT("Mid damage lockout"), Lockout, 0.2f, 1e-6f);

	// High damage: clamp upper bound 200 ms -> 0.2s.
	UArenaCombatStatics::ComputeKnockback(FVector::ForwardVector, 500.0f, Velocity, Lockout);
	TestEqual(TEXT("High damage lockout ceiling"), Lockout, 0.2f, 1e-6f);

	if (FMath::Abs(Lockout - 0.2f) > 1e-6f)
	{
		AddError(FString::Printf(
			TEXT("High-damage lockout was %.3fs, expected 0.2s. Clamp upper bound must be 200 ms."),
			Lockout));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCombatKnockbackDirectionTest,
	"ArenaFramework.Combat.Knockback.Direction", kArenaCombatTestFlags)
bool FArenaCombatKnockbackDirectionTest::RunTest(const FString&)
{
	FVector Velocity;
	float Lockout;

	UArenaCombatStatics::ComputeKnockback(FVector(0.0, 0.0, 1.0), 100.0f, Velocity, Lockout);
	TestEqual(TEXT("Upward knockback Z"), Velocity.Z, 1562.5, 1e-4);
	TestTrue(TEXT("Horizontal X zero"), FMath::IsNearlyZero(Velocity.X));
	TestTrue(TEXT("Horizontal Y zero"), FMath::IsNearlyZero(Velocity.Y));

	return true;
}

#endif // WITH_AUTOMATION_TESTS
