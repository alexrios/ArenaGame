// ArenaFramework

#pragma once

#include "InputAction.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "ArenaDefaultInputLayout.generated.h"

class UInputMappingContext;

/**
 * UInputAction whose player-mappable settings can be set from C++ (the stock
 * property is protected/editor-only; this project authors input in code).
 */
UCLASS()
class ARENAGAMEPLAY_API UArenaMappableInputAction : public UInputAction
{
	GENERATED_BODY()

public:
	void SetMappableSettings(UPlayerMappableKeySettings* Settings) { PlayerMappableKeySettings = Settings; }
};

/** One rebindable row on the settings screen: a (mapping name, key slot) pair. */
struct FArenaBindingRow
{
	FName MappingName;
	EPlayerMappableKeySlot Slot = EPlayerMappableKeySlot::First;
	const TCHAR* DisplayName = TEXT("");
};

/**
 * The one C++-authored input layout (no assets): actions + default key mapping
 * context, actions tagged player-mappable so EnhancedInputUserSettings can
 * rebind and persist them. Built by the character for play and by the settings
 * screen for enumeration - mappable names and the key order per action (which
 * determines slots) are the stable contract between the two and the save file.
 *
 * Callers must immediately store the returned pointers in UPROPERTYs; nothing
 * here roots them against GC.
 */
struct ARENAGAMEPLAY_API FArenaDefaultInputLayout
{
	UInputMappingContext* Context = nullptr;

	// Four independent Boolean actions rather than one shared Axis2D "Move"
	// action with per-slot modifiers - see Input_Move's callers in
	// ArenaCharacter.cpp for why (UE 5.8 EnhancedInput bug: rebuilding player-
	// mappable control mappings resolves a mapping's *currently bound key* via
	// a query that never filters by PlayerMappableKeySlot, so every key
	// registered under one shared MappingName gets cross-applied with every
	// other slot's modifiers - fine for same-modifier alt-key slots like
	// Crouch/NextWeapon/PrevWeapon below, but silently corrupts an axis built
	// from four *different* per-slot modifiers into a constant value).
	UInputAction* MoveForward = nullptr;
	UInputAction* MoveBackward = nullptr;
	UInputAction* MoveRight = nullptr;
	UInputAction* MoveLeft = nullptr;
	UInputAction* Look = nullptr;
	UInputAction* Jump = nullptr;
	UInputAction* Crouch = nullptr;
	UInputAction* Fire = nullptr;
	UInputAction* NextWeapon = nullptr;
	UInputAction* PrevWeapon = nullptr;
	UInputAction* Scoreboard = nullptr;

	static FArenaDefaultInputLayout Build(UObject* Outer);

	// Settings-screen rows in display order (Look/mouse excluded).
	static const TArray<FArenaBindingRow>& BindingRows();
};
