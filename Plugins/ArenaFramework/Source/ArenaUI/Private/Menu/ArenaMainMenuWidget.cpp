// ArenaFramework

#include "Menu/ArenaMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

TSharedRef<SWidget> UArenaMainMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildHierarchy();
	}
	return Super::RebuildWidget();
}

UButton* UArenaMainMenuWidget::MakeButton(UVerticalBox* Parent, const FString& Label, FName Handler)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(Label));
	Text->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	Button->AddChild(Text);

	FScriptDelegate Delegate;
	Delegate.BindUFunction(this, Handler);
	Button->OnClicked.Add(Delegate);

	UVerticalBoxSlot* BoxSlot = Parent->AddChildToVerticalBox(Button);
	BoxSlot->SetPadding(FMargin(0.0f, 4.0f));
	BoxSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UArenaMainMenuWidget::BuildHierarchy()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ColumnSlot->SetAutoSize(true);

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
	Title->SetText(FText::FromString(TEXT("ARENA")));
	FSlateFontInfo TitleFont = Title->GetFont();
	TitleFont.Size = 48;
	Title->SetFont(TitleFont);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Title);
	TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 24.0f));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	MakeButton(Column, TEXT("Host Free For All"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnHostFFA));
	MakeButton(Column, TEXT("Host Team Deathmatch"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnHostTDM));
	MakeButton(Column, TEXT("Host Duel"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnHostDuel));
	MakeButton(Column, TEXT("Host Capture The Flag"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnHostCTF));
	MakeButton(Column, TEXT("Movement Gym"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnGym));

	UHorizontalBox* JoinRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	IpBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	IpBox->SetHintText(FText::FromString(TEXT("127.0.0.1")));
	UHorizontalBoxSlot* IpSlot = JoinRow->AddChildToHorizontalBox(IpBox);
	IpSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	IpSlot->SetVerticalAlignment(VAlign_Center);

	UButton* JoinButton = WidgetTree->ConstructWidget<UButton>();
	UTextBlock* JoinText = WidgetTree->ConstructWidget<UTextBlock>();
	JoinText->SetText(FText::FromString(TEXT("Join IP")));
	JoinText->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	JoinButton->AddChild(JoinText);
	FScriptDelegate JoinDelegate;
	JoinDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnJoin));
	JoinButton->OnClicked.Add(JoinDelegate);
	JoinRow->AddChildToHorizontalBox(JoinButton);

	UVerticalBoxSlot* JoinRowSlot = Column->AddChildToVerticalBox(JoinRow);
	JoinRowSlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 4.0f));
	JoinRowSlot->SetHorizontalAlignment(HAlign_Fill);

	MakeButton(Column, TEXT("Quit"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnQuit));
}

void UArenaMainMenuWidget::HostMatch(const FString& Map, const FString& Mode)
{
	UGameplayStatics::OpenLevel(this, FName(*Map), true,
		FString::Printf(TEXT("listen?game=%s"), *Mode));
}

void UArenaMainMenuWidget::OnHostFFA() { HostMatch(TEXT("DM_Crossfire"), TEXT("ffa")); }
void UArenaMainMenuWidget::OnHostTDM() { HostMatch(TEXT("DM_Crossfire"), TEXT("tdm")); }
void UArenaMainMenuWidget::OnHostDuel() { HostMatch(TEXT("DM_Crossfire"), TEXT("duel")); }
void UArenaMainMenuWidget::OnHostCTF() { HostMatch(TEXT("CTF_Face"), TEXT("ctf")); }
void UArenaMainMenuWidget::OnGym() { HostMatch(TEXT("L_MovementGym"), TEXT("ffa")); }

void UArenaMainMenuWidget::OnJoin()
{
	const FString Ip = IpBox ? IpBox->GetText().ToString() : FString();
	if (APlayerController* PC = GetOwningPlayer(); PC && !Ip.IsEmpty())
	{
		PC->ClientTravel(Ip, ETravelType::TRAVEL_Absolute);
	}
}

void UArenaMainMenuWidget::OnQuit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
