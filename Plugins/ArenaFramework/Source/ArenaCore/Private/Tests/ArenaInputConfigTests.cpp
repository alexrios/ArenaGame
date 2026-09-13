// ArenaFramework

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Input/ArenaInputConfig.h"
#include "InputAction.h"

// UArenaInputConfig maps gameplay tags to UInputActions. Drift between the tag used
// at runtime and the tag stored in the config asset is a common source of "input does
// nothing" bugs. These tests pin the lookup contract and error messages point at the
// likely mismatch.

static const EAutomationTestFlags kArenaInputConfigTestFlags =
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInputConfigFindNativeActionTest,
	"ArenaFramework.Input.InputConfig.FindNativeAction", kArenaInputConfigTestFlags)
bool FArenaInputConfigFindNativeActionTest::RunTest(const FString&)
{
	UArenaInputConfig* Config = NewObject<UArenaInputConfig>(GetTransientPackage());
	UInputAction* MoveAction = NewObject<UInputAction>(Config);
	UInputAction* JumpAction = NewObject<UInputAction>(Config);

	Config->NativeInputActions.Add({ MoveAction, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Move")) });
	Config->NativeInputActions.Add({ JumpAction, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Jump")) });

	TestTrue(TEXT("FindNativeInputActionForTag returns Move action"),
		Config->FindNativeInputActionForTag(FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Move")), false) == MoveAction);
	TestTrue(TEXT("FindNativeInputActionForTag returns Jump action"),
		Config->FindNativeInputActionForTag(FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Jump")), false) == JumpAction);

	if (Config->FindNativeInputActionForTag(FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Move")), false) != MoveAction)
	{
		AddError(TEXT("Move action lookup failed. Ensure the config row's InputTag is exactly 'Arena.Input.Move' and the InputAction pointer is non-null."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInputConfigFindNativeActionMissingTest,
	"ArenaFramework.Input.InputConfig.FindNativeActionMissing", kArenaInputConfigTestFlags)
bool FArenaInputConfigFindNativeActionMissingTest::RunTest(const FString&)
{
	UArenaInputConfig* Config = NewObject<UArenaInputConfig>(GetTransientPackage());
	UInputAction* MoveAction = NewObject<UInputAction>(Config);
	Config->NativeInputActions.Add({ MoveAction, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Move")) });

	const FGameplayTag MissingTag = FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Fire"));
	const UInputAction* Found = Config->FindNativeInputActionForTag(MissingTag, false);

	TestNull(TEXT("Missing native action returns nullptr"), Found);
	if (Found != nullptr)
	{
		AddError(FString::Printf(
			TEXT("Lookup for missing tag %s returned a non-null action. A row may be tagged incorrectly."),
			*MissingTag.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInputConfigNullActionSkippedTest,
	"ArenaFramework.Input.InputConfig.NullActionSkipped", kArenaInputConfigTestFlags)
bool FArenaInputConfigNullActionSkippedTest::RunTest(const FString&)
{
	UArenaInputConfig* Config = NewObject<UArenaInputConfig>(GetTransientPackage());
	UInputAction* JumpAction = NewObject<UInputAction>(Config);

	// A null action entry must be skipped; otherwise a partially-populated config could
	// return nullptr even when a valid entry exists for the same tag later in the array.
	Config->NativeInputActions.Add({ nullptr, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Jump")) });
	Config->NativeInputActions.Add({ JumpAction, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Jump")) });

	TestTrue(TEXT("Null action entry is skipped"),
		Config->FindNativeInputActionForTag(FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Jump")), false) == JumpAction);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInputConfigFindAbilityActionTest,
	"ArenaFramework.Input.InputConfig.FindAbilityAction", kArenaInputConfigTestFlags)
bool FArenaInputConfigFindAbilityActionTest::RunTest(const FString&)
{
	UArenaInputConfig* Config = NewObject<UArenaInputConfig>(GetTransientPackage());
	UInputAction* FireAction = NewObject<UInputAction>(Config);
	Config->AbilityInputActions.Add({ FireAction, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Fire")) });

	TestTrue(TEXT("FindAbilityInputActionForTag returns Fire action"),
		Config->FindAbilityInputActionForTag(FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Fire")), false) == FireAction);

	const FGameplayTag MissingTag = FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Jump"));
	TestNull(TEXT("Missing ability action returns nullptr"),
		Config->FindAbilityInputActionForTag(MissingTag, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInputConfigNativeVsAbilitySeparationTest,
	"ArenaFramework.Input.InputConfig.NativeVsAbilitySeparation", kArenaInputConfigTestFlags)
bool FArenaInputConfigNativeVsAbilitySeparationTest::RunTest(const FString&)
{
	UArenaInputConfig* Config = NewObject<UArenaInputConfig>(GetTransientPackage());
	UInputAction* FireAction = NewObject<UInputAction>(Config);
	Config->AbilityInputActions.Add({ FireAction, FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Fire")) });

	const FGameplayTag FireTag = FGameplayTag::RequestGameplayTag(TEXT("Arena.Input.Fire"));
	TestNull(TEXT("Ability action is not returned by native lookup"),
		Config->FindNativeInputActionForTag(FireTag, false));
	TestTrue(TEXT("Ability action is returned by ability lookup"),
		Config->FindAbilityInputActionForTag(FireTag, false) == FireAction);

	if (Config->FindNativeInputActionForTag(FireTag, false) != nullptr)
	{
		AddError(TEXT("Fire was found in NativeInputActions; if it is an ability-bound action it should live in AbilityInputActions instead."));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
