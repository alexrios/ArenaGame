// ArenaFramework

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Input/ArenaDefaultInputLayout.h"

// BindingRows() is the stable contract between the in-game default layout (Build()) and the
// settings screen. If it drifts from Build(), rebinding stops persisting correctly. These tests
// catch drift and name the exact row that changed.

static const EAutomationTestFlags kArenaInputTestFlags =
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDefaultInputLayoutBindingRowCountTest,
	"ArenaFramework.Input.DefaultLayout.BindingRowCount", kArenaInputTestFlags)
bool FArenaDefaultInputLayoutBindingRowCountTest::RunTest(const FString&)
{
	const TArray<FArenaBindingRow>& Rows = FArenaDefaultInputLayout::BindingRows();

	// Build() creates 10 mappable actions (MoveForward/Backward/Right/Left, Jump, Crouch,
	// Fire, NextWeapon, PrevWeapon, Scoreboard). Crouch/NextWeapon/PrevWeapon each have two
	// slots; the four move actions and Jump/Fire/Scoreboard have one slot -> 13 rows.
	TestEqual(TEXT("BindingRows count matches Build() mappable actions"),
		Rows.Num(), 13);

	if (Rows.Num() != 13)
	{
		AddError(FString::Printf(
			TEXT("Expected 13 rows but found %d. When adding or removing a mappable action "
				 "in FArenaDefaultInputLayout::Build(), update BindingRows() so the settings "
				 "screen lists it in the same order."), Rows.Num()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDefaultInputLayoutBindingRowOrderTest,
	"ArenaFramework.Input.DefaultLayout.BindingRowOrder", kArenaInputTestFlags)
bool FArenaDefaultInputLayoutBindingRowOrderTest::RunTest(const FString&)
{
	const TArray<FArenaBindingRow>& Rows = FArenaDefaultInputLayout::BindingRows();

	struct FExpectedRow
	{
		const TCHAR* MappingName;
		EPlayerMappableKeySlot Slot;
		const TCHAR* DisplayName;
	};
	const TArray<FExpectedRow> Expected = {
		{ TEXT("MoveForward"),  EPlayerMappableKeySlot::First,  TEXT("Move Forward") },
		{ TEXT("MoveBackward"), EPlayerMappableKeySlot::First,  TEXT("Move Backward") },
		{ TEXT("MoveRight"),    EPlayerMappableKeySlot::First,  TEXT("Move Right") },
		{ TEXT("MoveLeft"),     EPlayerMappableKeySlot::First,  TEXT("Move Left") },
		{ TEXT("Jump"),         EPlayerMappableKeySlot::First,  TEXT("Jump") },
		{ TEXT("Crouch"),       EPlayerMappableKeySlot::First,  TEXT("Crouch") },
		{ TEXT("Crouch"),       EPlayerMappableKeySlot::Second, TEXT("Crouch (alt)") },
		{ TEXT("Fire"),         EPlayerMappableKeySlot::First,  TEXT("Fire") },
		{ TEXT("NextWeapon"),   EPlayerMappableKeySlot::First,  TEXT("Next Weapon") },
		{ TEXT("NextWeapon"),   EPlayerMappableKeySlot::Second, TEXT("Next Weapon (alt)") },
		{ TEXT("PrevWeapon"),   EPlayerMappableKeySlot::First,  TEXT("Prev Weapon") },
		{ TEXT("PrevWeapon"),   EPlayerMappableKeySlot::Second, TEXT("Prev Weapon (alt)") },
		{ TEXT("Scoreboard"),   EPlayerMappableKeySlot::First,  TEXT("Scoreboard") },
	};

	const int32 CommonCount = FMath::Min(Rows.Num(), Expected.Num());
	for (int32 i = 0; i < CommonCount; ++i)
	{
		const FArenaBindingRow& Row = Rows[i];
		const FExpectedRow& Exp = Expected[i];

		TestTrue(FString::Printf(TEXT("row %d mapping name matches"), i),
			Row.MappingName == FName(Exp.MappingName));
		TestEqual(FString::Printf(TEXT("row %d slot matches"), i),
			Row.Slot, Exp.Slot);
		TestTrue(FString::Printf(TEXT("row %d display name matches"), i),
			FCString::Strcmp(Row.DisplayName, Exp.DisplayName) == 0);

		if (Row.MappingName != FName(Exp.MappingName) || Row.Slot != Exp.Slot ||
			FCString::Strcmp(Row.DisplayName, Exp.DisplayName) != 0)
		{
			AddError(FString::Printf(
				TEXT("Row %d mismatch: expected (%s, slot %d, %s), got (%s, slot %d, %s). "
					 "Keep BindingRows() in sync with the MapKey order in Build()."),
				i, Exp.MappingName, static_cast<int32>(Exp.Slot), Exp.DisplayName,
				*Row.MappingName.ToString(), static_cast<int32>(Row.Slot), Row.DisplayName));
		}
	}

	if (Rows.Num() != Expected.Num())
	{
		AddError(FString::Printf(
			TEXT("Row count mismatch: expected %d, got %d. Add missing rows to BindingRows() "
				 "or remove rows for actions no longer built."), Expected.Num(), Rows.Num()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDefaultInputLayoutNoDuplicateBindingsTest,
	"ArenaFramework.Input.DefaultLayout.NoDuplicateBindings", kArenaInputTestFlags)
bool FArenaDefaultInputLayoutNoDuplicateBindingsTest::RunTest(const FString&)
{
	const TArray<FArenaBindingRow>& Rows = FArenaDefaultInputLayout::BindingRows();

	// A (MappingName, Slot) pair must be unique: EnhancedInputUserSettings uses that tuple as the
	// persistent key, so duplicates would collide and one binding would be silently dropped.
	TMap<FName, TSet<EPlayerMappableKeySlot>> Seen;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const FArenaBindingRow& Row = Rows[i];
		TSet<EPlayerMappableKeySlot>& Slots = Seen.FindOrAdd(Row.MappingName);
		if (!Slots.Contains(Row.Slot))
		{
			Slots.Add(Row.Slot);
			continue;
		}

		AddError(FString::Printf(
			TEXT("Duplicate binding row at index %d: (%s, slot %d) already appeared. "
				 "Each (MappingName, Slot) pair may only exist once in BindingRows()."),
			i, *Row.MappingName.ToString(), static_cast<int32>(Row.Slot)));
		return false;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDefaultInputLayoutLookExcludedTest,
	"ArenaFramework.Input.DefaultLayout.LookExcluded", kArenaInputTestFlags)
bool FArenaDefaultInputLayoutLookExcludedTest::RunTest(const FString&)
{
	const TArray<FArenaBindingRow>& Rows = FArenaDefaultInputLayout::BindingRows();

	// Look is intentionally non-mappable raw mouse; it must never appear as a rebindable row.
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const FArenaBindingRow& Row = Rows[i];
		if (Row.MappingName == FName(TEXT("Look")))
		{
			AddError(FString::Printf(
				TEXT("Look appeared as a binding row at index %d. Look is raw mouse and must "
					 "not be player-mappable; remove it from BindingRows()."), i));
			return false;
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
