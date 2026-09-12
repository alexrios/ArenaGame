// ArenaFramework
#include "Menu/ArenaScoreboardWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Modes/ArenaGameState.h"
#include "Player/ArenaPlayerState.h"

namespace
{
	UTextBlock* Cell(UWidgetTree* Tree, UHorizontalBox* Row, const FString& Value, float Weight,
		const FLinearColor& Color, bool bName = false)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(Value));
		Text->SetColorAndOpacity(FSlateColor(Color));
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = 16;
		Text->SetFont(Font);
		Text->SetJustification(bName ? ETextJustify::Left : ETextJustify::Right);
		Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Text);
		Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Weight;
		Slot->SetSize(Size);
		Slot->SetPadding(FMargin(6, 0));
		Slot->SetVerticalAlignment(VAlign_Center);
		return Text;
	}

	USizeBox* PortraitCell(UWidgetTree* Tree, UHorizontalBox* Row)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>();
		Box->SetWidthOverride(30);
		Box->SetHeightOverride(30);
		Row->AddChildToHorizontalBox(Box)->SetPadding(FMargin(0, 2, 8, 2));
		return Box;
	}
}

TSharedRef<SWidget> UArenaScoreboardWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>();
		WidgetTree->RootWidget = Root;
		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
		PortraitCell(WidgetTree, Header);
		const FLinearColor Muted(0.55f, 0.72f, 0.85f);
		Cell(WidgetTree, Header, TEXT("PLAYER"), 4.0f, Muted, true);
		for (const TCHAR* Label : { TEXT("FRAGS"), TEXT("KILLS"), TEXT("DEATHS"), TEXT("PING") })
			Cell(WidgetTree, Header, Label, 1.0f, Muted);
		Root->AddChildToVerticalBox(Header)->SetPadding(FMargin(8, 0, 22, 8));
		Scroll = WidgetTree->ConstructWidget<UScrollBox>();
		Scroll->SetAlwaysShowScrollbar(true);
		Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::Always);
		USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>();
		Height->SetHeightOverride(360);
		Height->AddChild(Scroll);
		Root->AddChildToVerticalBox(Height);
		Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Rows);
	}
	return Super::RebuildWidget();
}

UTexture2D* UArenaScoreboardWidget::Portrait(FName Model, uint8 Team)
{
	FString Name = Model.ToString().ToLower();
	if (!Name.IsEmpty()) Name[0] = FChar::ToUpper(Name[0]);
	const FString Suffix = Team == 0 ? TEXT("_Red") : Team == 1 ? TEXT("_Blue") : TEXT("");
	const FString Key = TEXT("T_Portrait_") + Name + Suffix;
	if (const TObjectPtr<UTexture2D>* Cached = Portraits.Find(Key)) return Cached->Get();
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/UI/Portraits/%s.%s"), *Key, *Key);
	UTexture2D* Texture = Cast<UTexture2D>(FSoftObjectPath(Path).TryLoad());
	Portraits.Add(Key, Texture);
	return Texture;
}

void UArenaScoreboardWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	RefreshIn -= DeltaSeconds;
	if (RefreshIn <= 0.0f)
	{
		RefreshIn = 0.25f;
		RefreshRows();
	}
}

void UArenaScoreboardWidget::RefreshRows()
{
	const AArenaGameState* GS = GetWorld() ? GetWorld()->GetGameState<AArenaGameState>() : nullptr;
	if (!GS || !Rows) return;
	TArray<const AArenaPlayerState*> Players;
	for (APlayerState* State : GS->PlayerArray)
		if (const AArenaPlayerState* Player = Cast<AArenaPlayerState>(State)) Players.Add(Player);
	Players.Sort([](const AArenaPlayerState& A, const AArenaPlayerState& B)
	{
		return A.GetScore() == B.GetScore() ? A.GetPlayerId() < B.GetPlayerId() : A.GetScore() > B.GetScore();
	});
	FString Snapshot;
	for (const AArenaPlayerState* P : Players)
		Snapshot += FString::Printf(TEXT("%d|%s|%s|%d|%d|%d|%d|%d;"), P->GetPlayerId(), *P->GetPlayerName(),
			*P->CharacterModel.ToString(), P->TeamId, FMath::RoundToInt(P->GetScore()), P->Kills, P->Deaths, FMath::RoundToInt(P->GetPingInMilliseconds()));
	if (Snapshot == LastSnapshot) return;
	LastSnapshot = MoveTemp(Snapshot);
	const float Offset = Scroll->GetScrollOffset();
	Rows->ClearChildren();
	const APlayerState* Local = GetOwningPlayer() ? GetOwningPlayer()->PlayerState.Get() : nullptr;
	int32 Index = 0;
	for (const AArenaPlayerState* P : Players)
	{
		UBorder* Background = WidgetTree->ConstructWidget<UBorder>();
		Background->SetBrushColor(P == Local ? FLinearColor(0.04f, 0.16f, 0.23f)
			: (Index++ % 2 ? FLinearColor(0.023f, 0.036f, 0.055f) : FLinearColor(0.016f, 0.026f, 0.042f)));
		Background->SetPadding(FMargin(8, 3));
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Background->AddChild(Row);
		USizeBox* PortraitBox = PortraitCell(WidgetTree, Row);
		if (UTexture2D* Texture = Portrait(P->CharacterModel, P->TeamId))
		{
			UImage* Image = WidgetTree->ConstructWidget<UImage>();
			Image->SetBrushFromTexture(Texture);
			PortraitBox->AddChild(Image);
		}
		else
		{
			UTextBlock* Missing = WidgetTree->ConstructWidget<UTextBlock>();
			Missing->SetText(FText::FromString(TEXT("?")));
			Missing->SetJustification(ETextJustify::Center);
			PortraitBox->AddChild(Missing);
		}
		const FLinearColor Team = P->TeamId == 0 ? FLinearColor(1.0f, 0.34f, 0.29f)
			: P->TeamId == 1 ? FLinearColor(0.32f, 0.70f, 1.0f) : FLinearColor(0.9f, 0.94f, 1.0f);
		Cell(WidgetTree, Row, P->GetPlayerName(), 4.0f, Team, true);
		for (int32 Value : {FMath::RoundToInt(P->GetScore()), P->Kills, P->Deaths, FMath::RoundToInt(P->GetPingInMilliseconds())})
			Cell(WidgetTree, Row, FString::FromInt(Value), 1.0f, FLinearColor(0.9f, 0.94f, 1.0f));
		Rows->AddChildToVerticalBox(Background)->SetPadding(FMargin(0, 1));
	}
	// Rows are rebuilt during tick, after Slate's normal prepass. Measure them
	// immediately so the first rendered frame never stacks zero-height rows.
	ForceLayoutPrepass();
	Scroll->SetScrollOffset(Offset);
}

void UArenaScoreboardWidget::ScrollRows(float Direction)
{
	if (Scroll) Scroll->SetScrollOffset(FMath::Max(0.0f, Scroll->GetScrollOffset() + Direction * 160.0f));
}

UArenaScoreboardPanelWidget::UArenaScoreboardPanelWidget(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	bFramePanel = true;
	bDimBackground = true;
	PanelWidth = 880.0f;
}

void UArenaScoreboardPanelWidget::BuildPanel(UVerticalBox* Column)
{
	AddTitle(Column, TEXT("SCOREBOARD"), 26);
	Table = WidgetTree->ConstructWidget<UArenaScoreboardWidget>();
	Table->SetOwningPlayer(GetOwningPlayer());
	Column->AddChildToVerticalBox(Table);
	UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>();
	Hint->SetText(FText::FromString(TEXT("PAGE UP / PAGE DOWN  •  SCROLL PLAYERS")));
	FSlateFontInfo Font = Hint->GetFont(); Font.Size = 12; Hint->SetFont(Font);
	Hint->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.72f, 0.85f)));
	Column->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0, 12, 0, 0));
}

void UArenaScoreboardPanelWidget::ScrollRows(float Direction)
{
	if (Table) Table->ScrollRows(Direction);
}
