// ArenaFramework

#include "Input/ArenaDefaultInputLayout.h"

#include "EnhancedActionKeyMapping.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "PlayerMappableKeySettings.h"

namespace
{
	// Tag an action player-mappable so EnhancedInputUserSettings picks its key
	// mappings up (name is the rebind identity persisted in the user's save;
	// multiple keys on one action land in successive slots, in MapKey order).
	UArenaMappableInputAction* MakeMappableAction(UObject* Outer, FName ObjectName, EInputActionValueType ValueType,
		FName MappingName, const TCHAR* DisplayName)
	{
		UArenaMappableInputAction* Action = NewObject<UArenaMappableInputAction>(Outer, ObjectName);
		Action->ValueType = ValueType;

		UPlayerMappableKeySettings* Settings = NewObject<UPlayerMappableKeySettings>(Action);
		Settings->Name = MappingName;
		Settings->DisplayName = FText::FromString(DisplayName);
		Action->SetMappableSettings(Settings);
		return Action;
	}
}

const TArray<FArenaBindingRow>& FArenaDefaultInputLayout::BindingRows()
{
	// Slots follow the MapKey order per action in Build() below.
	static const TArray<FArenaBindingRow> Rows = {
		{ TEXT("Move"), EPlayerMappableKeySlot::First, TEXT("Move Forward") },
		{ TEXT("Move"), EPlayerMappableKeySlot::Second, TEXT("Move Backward") },
		{ TEXT("Move"), EPlayerMappableKeySlot::Third, TEXT("Move Right") },
		{ TEXT("Move"), EPlayerMappableKeySlot::Fourth, TEXT("Move Left") },
		{ TEXT("Jump"), EPlayerMappableKeySlot::First, TEXT("Jump") },
		{ TEXT("Crouch"), EPlayerMappableKeySlot::First, TEXT("Crouch") },
		{ TEXT("Crouch"), EPlayerMappableKeySlot::Second, TEXT("Crouch (alt)") },
		{ TEXT("Fire"), EPlayerMappableKeySlot::First, TEXT("Fire") },
		{ TEXT("NextWeapon"), EPlayerMappableKeySlot::First, TEXT("Next Weapon") },
		{ TEXT("NextWeapon"), EPlayerMappableKeySlot::Second, TEXT("Next Weapon (alt)") },
		{ TEXT("PrevWeapon"), EPlayerMappableKeySlot::First, TEXT("Prev Weapon") },
		{ TEXT("PrevWeapon"), EPlayerMappableKeySlot::Second, TEXT("Prev Weapon (alt)") },
		{ TEXT("Scoreboard"), EPlayerMappableKeySlot::First, TEXT("Scoreboard") },
	};
	return Rows;
}

FArenaDefaultInputLayout FArenaDefaultInputLayout::Build(UObject* Outer)
{
	FArenaDefaultInputLayout Layout;

	Layout.Move = MakeMappableAction(Outer, TEXT("IA_Arena_Move"), EInputActionValueType::Axis2D,
		TEXT("Move"), TEXT("Move"));

	// Look stays non-mappable (raw mouse).
	Layout.Look = NewObject<UInputAction>(Outer, TEXT("IA_Arena_Look"));
	Layout.Look->ValueType = EInputActionValueType::Axis2D;

	Layout.Jump = MakeMappableAction(Outer, TEXT("IA_Arena_Jump"), EInputActionValueType::Boolean,
		TEXT("Jump"), TEXT("Jump"));
	Layout.Crouch = MakeMappableAction(Outer, TEXT("IA_Arena_Crouch"), EInputActionValueType::Boolean,
		TEXT("Crouch"), TEXT("Crouch"));
	Layout.Fire = MakeMappableAction(Outer, TEXT("IA_Arena_Fire"), EInputActionValueType::Boolean,
		TEXT("Fire"), TEXT("Fire"));
	Layout.NextWeapon = MakeMappableAction(Outer, TEXT("IA_Arena_NextWeapon"), EInputActionValueType::Boolean,
		TEXT("NextWeapon"), TEXT("Next Weapon"));
	Layout.PrevWeapon = MakeMappableAction(Outer, TEXT("IA_Arena_PrevWeapon"), EInputActionValueType::Boolean,
		TEXT("PrevWeapon"), TEXT("Prev Weapon"));
	Layout.Scoreboard = MakeMappableAction(Outer, TEXT("IA_Arena_Scoreboard"), EInputActionValueType::Boolean,
		TEXT("Scoreboard"), TEXT("Scoreboard"));

	UInputMappingContext* Context = NewObject<UInputMappingContext>(Outer, TEXT("IMC_Arena_Default"));
	Layout.Context = Context;

	// Move: X = right, Y = forward (UE template convention). MapKey order is
	// the slot order in BindingRows(): W, S, D, A.
	{
		// W -> +Y
		FEnhancedActionKeyMapping& W = Context->MapKey(Layout.Move, EKeys::W);
		UInputModifierSwizzleAxis* SwizzleW = NewObject<UInputModifierSwizzleAxis>(Outer);
		SwizzleW->Order = EInputAxisSwizzle::YXZ;
		W.Modifiers.Add(SwizzleW);

		// S -> -Y
		FEnhancedActionKeyMapping& S = Context->MapKey(Layout.Move, EKeys::S);
		UInputModifierSwizzleAxis* SwizzleS = NewObject<UInputModifierSwizzleAxis>(Outer);
		SwizzleS->Order = EInputAxisSwizzle::YXZ;
		S.Modifiers.Add(SwizzleS);
		S.Modifiers.Add(NewObject<UInputModifierNegate>(Outer));

		// D -> +X
		Context->MapKey(Layout.Move, EKeys::D);

		// A -> -X
		FEnhancedActionKeyMapping& A = Context->MapKey(Layout.Move, EKeys::A);
		A.Modifiers.Add(NewObject<UInputModifierNegate>(Outer));
	}

	// Look: mouse XY; negate Y so mouse-up looks up.
	{
		FEnhancedActionKeyMapping& Mouse = Context->MapKey(Layout.Look, EKeys::Mouse2D);
		UInputModifierNegate* NegateY = NewObject<UInputModifierNegate>(Outer);
		NegateY->bX = false;
		NegateY->bY = true;
		NegateY->bZ = false;
		Mouse.Modifiers.Add(NegateY);
	}

	Context->MapKey(Layout.Jump, EKeys::SpaceBar);
	Context->MapKey(Layout.Crouch, EKeys::LeftControl);
	Context->MapKey(Layout.Crouch, EKeys::C);
	Context->MapKey(Layout.Fire, EKeys::LeftMouseButton);
	Context->MapKey(Layout.NextWeapon, EKeys::MouseScrollUp);
	Context->MapKey(Layout.NextWeapon, EKeys::E);
	Context->MapKey(Layout.PrevWeapon, EKeys::MouseScrollDown);
	Context->MapKey(Layout.PrevWeapon, EKeys::Q);
	Context->MapKey(Layout.Scoreboard, EKeys::Tab);

	return Layout;
}
