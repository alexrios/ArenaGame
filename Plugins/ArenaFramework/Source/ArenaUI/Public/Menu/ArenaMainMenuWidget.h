// ArenaFramework

#pragma once

#include "Blueprint/UserWidget.h"
#include "ArenaMainMenuWidget.generated.h"

class UButton;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;

/**
 * Main menu v0, built entirely in C++ (no widget Blueprint assets): host a
 * listen server per mode, free-roam the movement gym, join by IP, quit.
 * Limits/bots come from Arena Framework project settings; the URL only picks
 * mode + map (the Q3 "create server" screen reduced to one column).
 */
UCLASS()
class ARENAUI_API UArenaMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	void BuildHierarchy();
	UButton* MakeButton(UVerticalBox* Parent, const FString& Label, FName Handler);

	// Travels as a listen host so LAN/IP clients can join.
	void HostMatch(const FString& Map, const FString& Mode);

	UFUNCTION() void OnHostFFA();
	UFUNCTION() void OnHostTDM();
	UFUNCTION() void OnHostDuel();
	UFUNCTION() void OnHostCTF();
	UFUNCTION() void OnGym();
	UFUNCTION() void OnJoin();
	UFUNCTION() void OnQuit();

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> IpBox;
};
