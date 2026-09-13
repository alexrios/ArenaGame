// ArenaFramework

#include "Menu/ArenaMainMenuWidget.h"
#include "Modes/ArenaTrainingGameMode.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/GameplayStatics.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"

namespace
{
void StyleMenuInput(UEditableTextBox* Input)
{
	FEditableTextBoxStyle Style = Input->GetWidgetStyle();
	Style.TextStyle.Font.Size = 18;
	Style.ForegroundColor = FSlateColor(FLinearColor::Black);
	Style.FocusedForegroundColor = FSlateColor(FLinearColor::Black);
	Input->SetWidgetStyle(Style);
}
}

UArenaMainMenuWidget::UArenaMainMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bFramePanel = true;
}

void UArenaMainMenuWidget::BuildPanel(UVerticalBox* Column)
{
	Switcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	Column->AddChildToVerticalBox(Switcher);

	UVerticalBox* MainPage = WidgetTree->ConstructWidget<UVerticalBox>();
	Switcher->AddChild(MainPage);
	BuildMainPage(MainPage);

	UVerticalBox* CreatePage = WidgetTree->ConstructWidget<UVerticalBox>();
	Switcher->AddChild(CreatePage);
	BuildCreatePage(CreatePage);

	Switcher->SetActiveWidgetIndex(0);
}

void UArenaMainMenuWidget::BuildMainPage(UVerticalBox* Page)
{
	AddTitle(Page, TEXT("ARENA"), 48);

	MakeButton(Page, TEXT("Play"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnPlay));
	MakeButton(Page, TEXT("Training Center"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnTraining));

	UHorizontalBox* JoinRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	IpBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	StyleMenuInput(IpBox);
	IpBox->SetHintText(FText::FromString(TEXT("127.0.0.1")));
	UHorizontalBoxSlot* IpSlot = JoinRow->AddChildToHorizontalBox(IpBox);
	IpSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	IpSlot->SetVerticalAlignment(VAlign_Center);

	UButton* JoinButton = WidgetTree->ConstructWidget<UButton>();
	UTextBlock* JoinText = WidgetTree->ConstructWidget<UTextBlock>();
	JoinText->SetText(FText::FromString(TEXT("Join IP")));
	JoinText->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	FSlateFontInfo JoinFont = JoinText->GetFont();
	JoinFont.Size = 16;
	JoinText->SetFont(JoinFont);
	JoinButton->AddChild(JoinText);
	FScriptDelegate JoinDelegate;
	JoinDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnJoin));
	JoinButton->OnClicked.Add(JoinDelegate);
	JoinRow->AddChildToHorizontalBox(JoinButton);

	UVerticalBoxSlot* JoinRowSlot = Page->AddChildToVerticalBox(JoinRow);
	JoinRowSlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 4.0f));
	JoinRowSlot->SetHorizontalAlignment(HAlign_Fill);

	MakeButton(Page, TEXT("Settings"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, OpenSettings));
	MakeButton(Page, TEXT("Quit"), GET_FUNCTION_NAME_CHECKED(UArenaPanelWidget, QuitGame));
}

void UArenaMainMenuWidget::AddMapOption(const FString& DisplayName, const FString& LevelPath)
{
	if (!MapPathsByDisplayName.ContainsByPredicate([&](const TPair<FString, FString>& Pair) { return Pair.Key == DisplayName; }))
	{
		MapPathsByDisplayName.Emplace(DisplayName, LevelPath);
	}
}

UComboBoxString* UArenaMainMenuWidget::MakeCombo(const TArray<FString>& Options, const FString& Default)
{
	UComboBoxString* Combo = WidgetTree->ConstructWidget<UComboBoxString>();
	for (const FString& Option : Options)
	{
		Combo->AddOption(Option);
	}
	Combo->SetSelectedOption(Default);
	return Combo;
}

void UArenaMainMenuWidget::MakeRow(UVerticalBox* Parent, const FString& Label, UWidget* Control)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(Label));
	FSlateFontInfo LabelFont = Text->GetFont();
	LabelFont.Size = 18;
	Text->SetFont(LabelFont);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Text);
	LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LabelSlot->SetVerticalAlignment(VAlign_Center);
	LabelSlot->SetPadding(FMargin(0, 0, 12, 0));

	UHorizontalBoxSlot* ControlSlot = Row->AddChildToHorizontalBox(Control);
	ControlSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ControlSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.0f, 3.0f));
	RowSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UArenaMainMenuWidget::BuildCreatePage(UVerticalBox* Page)
{
	AddTitle(Page, TEXT("CREATE GAME"), 32);

	ModeCombo = MakeCombo({ TEXT("FFA"), TEXT("TDM"), TEXT("Duel"), TEXT("CTF") }, TEXT("FFA"));
	ModeCombo->OnSelectionChanged.AddDynamic(this, &UArenaMainMenuWidget::OnModeChanged);
	MakeRow(Page, TEXT("Mode"), ModeCombo);

	MapPathsByDisplayName.Reset();
	AddMapOption(TEXT("DM_Crossfire"), TEXT("/Game/Arena/Maps/DM_Crossfire"));
	AddMapOption(TEXT("CTF_Face"), TEXT("/Game/Arena/Maps/CTF_Face"));
	AddMapOption(TEXT("L_MovementGym"), TEXT("/Game/Arena/Maps/L_MovementGym"));

	// OA maps are produced by ImportOAMaps.py and can appear/disappear between
	// runs (batch B3 imports the full roster) - discover them instead of
	// hardcoding, so the combo always matches whatever's actually on disk.
	if (const IAssetRegistry* Registry = IAssetRegistry::Get())
	{
		TArray<FAssetData> Assets;
		Registry->GetAssetsByPath(FName(TEXT("/Game/Arena/Maps/OA")), Assets, /*bRecursive=*/true);
		Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
		for (const FAssetData& Asset : Assets)
		{
			if (Asset.AssetClassPath.GetAssetName() != TEXT("World"))
			{
				continue;
			}
			AddMapOption(Asset.AssetName.ToString(), Asset.GetSoftObjectPath().GetLongPackageName());
		}
	}

	MapCombo = WidgetTree->ConstructWidget<UComboBoxString>();
	for (const TPair<FString, FString>& Pair : MapPathsByDisplayName)
	{
		MapCombo->AddOption(Pair.Key);
	}
	MapCombo->SetSelectedOption(TEXT("DM_Crossfire"));
	MakeRow(Page, TEXT("Map"), MapCombo);

	BotsCombo = MakeCombo({ TEXT("0"), TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"),
		TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8") }, TEXT("3"));
	MakeRow(Page, TEXT("Bots"), BotsCombo);

	SkillCombo = MakeCombo({ TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5") }, TEXT("3"));
	MakeRow(Page, TEXT("Bot skill"), SkillCombo);

	ScoreLimitBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	StyleMenuInput(ScoreLimitBox);
	ScoreLimitBox->SetText(FText::FromString(TEXT("20")));
	MakeRow(Page, TEXT("Score limit"), ScoreLimitBox);

	TimeLimitBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	StyleMenuInput(TimeLimitBox);
	TimeLimitBox->SetText(FText::FromString(TEXT("0")));
	MakeRow(Page, TEXT("Time limit (min)"), TimeLimitBox);

	WarmupBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	StyleMenuInput(WarmupBox);
	WarmupBox->SetText(FText::FromString(TEXT("20")));
	MakeRow(Page, TEXT("Warmup (sec)"), WarmupBox);

	MakeButton(Page, TEXT("Start"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnStart));
	MakeButton(Page, TEXT("Back"), GET_FUNCTION_NAME_CHECKED(UArenaMainMenuWidget, OnBack));
}

void UArenaMainMenuWidget::OnTraining()
{
	AArenaTrainingGameMode::OpenTraining(this);
}

void UArenaMainMenuWidget::OnPlay()
{
	Switcher->SetActiveWidgetIndex(1);
}

void UArenaMainMenuWidget::OnBack()
{
	Switcher->SetActiveWidgetIndex(0);
}

void UArenaMainMenuWidget::OnModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	// Keep map and mode compatible: CTF needs the two-base map, others don't want it.
	if (SelectedItem == TEXT("CTF"))
	{
		MapCombo->SetSelectedOption(TEXT("CTF_Face"));
	}
	else if (MapCombo->GetSelectedOption() == TEXT("CTF_Face"))
	{
		MapCombo->SetSelectedOption(TEXT("DM_Crossfire"));
	}
}

void UArenaMainMenuWidget::OnStart()
{
	const FString Mode = ModeCombo->GetSelectedOption().ToLower();
	const FString SelectedMap = MapCombo->GetSelectedOption();
	const TPair<FString, FString>* MapEntry = MapPathsByDisplayName.FindByPredicate(
		[&](const TPair<FString, FString>& Pair) { return Pair.Key == SelectedMap; });
	const FString Map = MapEntry ? MapEntry->Value : SelectedMap;
	const int32 ScoreLimit = FCString::Atoi(*ScoreLimitBox->GetText().ToString());
	const int32 TimeLimit = FCString::Atoi(*TimeLimitBox->GetText().ToString());
	const int32 Warmup = FCString::Atoi(*WarmupBox->GetText().ToString());

	const FString Options = FString::Printf(TEXT("listen?game=%s?%s=%d?timelimit=%d?warmup=%d?bots=%s?botskill=%s"),
		*Mode,
		Mode == TEXT("ctf") ? TEXT("capturelimit") : TEXT("fraglimit"), ScoreLimit,
		TimeLimit, Warmup,
		*BotsCombo->GetSelectedOption(), *SkillCombo->GetSelectedOption());

	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

void UArenaMainMenuWidget::OnJoin()
{
	const FString Ip = IpBox ? IpBox->GetText().ToString() : FString();
	if (APlayerController* PC = GetOwningPlayer(); PC && !Ip.IsEmpty())
	{
		PC->ClientTravel(Ip, ETravelType::TRAVEL_Absolute);
	}
}
