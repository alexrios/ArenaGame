// ArenaFramework

#include "Player/ArenaDebugHUD.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Attributes/ArenaHealthSet.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Modes/ArenaFlag.h"
#include "GameFramework/GameMode.h"
#include "GameFramework/Pawn.h"
#include "Modes/ArenaGameState.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"
#include "Weapons/ArenaWeaponComponent.h"

void AArenaDebugHUD::DrawTextLine(const FString& Text, float X, float Y, const FLinearColor& Color, bool bLarge, bool bCenterX)
{
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text),
		bLarge ? GEngine->GetLargeFont() : GEngine->GetMediumFont(), Color);
	Item.EnableShadow(FLinearColor::Black);
	if (bCenterX)
	{
		Item.bCentreX = true;
	}
	Canvas->DrawItem(Item);
}

void AArenaDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	const bool bPostMatch = GS && GS->GetMatchState() == MatchState::WaitingPostMatch;

	if (const APawn* Pawn = GetOwningPawn())
	{
		if (!bPostMatch)
		{
			DrawStatusCluster(Pawn);
		}
	}

	DrawMatchInfo();
	DrawKillFeed();

	if (bPostMatch)
	{
		DrawResults();
	}
	else if (bShowScoreboard)
	{
		DrawScoreboard();
	}
}

void AArenaDebugHUD::DrawStatusCluster(const APawn* Pawn)
{
	const FVector Velocity = Pawn->GetVelocity();
	const float LateralSpeed = Velocity.Size2D();
	DrawTextLine(FString::Printf(TEXT("%4.0f uu/s   %4.0f ups   vz %+5.0f"),
		LateralSpeed, LateralSpeed / 3.125f, Velocity.Z),
		Canvas->SizeX * 0.5f, Canvas->SizeY - 60.0f, FLinearColor::Green, false, true);

	DrawRect(FLinearColor::White, Canvas->SizeX * 0.5f - 2.0f, Canvas->SizeY * 0.5f - 2.0f, 4.0f, 4.0f);

	// Hitmarker: four diagonal ticks for 0.2s after a confirmed hit.
	if (GetWorld()->GetTimeSeconds() - LastHitConfirmTime < 0.2f)
	{
		const float CX = Canvas->SizeX * 0.5f, CY = Canvas->SizeY * 0.5f;
		for (const FVector2D& Dir : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) })
		{
			Draw2DLine(CX + Dir.X * 8, CY + Dir.Y * 8, CX + Dir.X * 16, CY + Dir.Y * 16, FColor::Red);
		}
	}

	const AArenaPlayerState* ArenaPS = Pawn->GetPlayerState<AArenaPlayerState>();
	const UAbilitySystemComponent* ASC = ArenaPS ? ArenaPS->GetArenaAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	const float Health = ASC->GetNumericAttribute(UArenaHealthSet::GetHealthAttribute());
	const float Armor = ASC->GetNumericAttribute(UArenaHealthSet::GetArmorAttribute());
	const FLinearColor HealthColor =
		Health < 25.0f ? FLinearColor::Red :
		Health < 50.0f ? FLinearColor::Yellow : FLinearColor::White;

	DrawTextLine(FString::Printf(TEXT("HP %3.0f   AP %3.0f"), Health, Armor),
		Canvas->SizeX * 0.5f - 200.0f, Canvas->SizeY - 100.0f, HealthColor, true);

	if (const AArenaCharacter* Character = Cast<AArenaCharacter>(Pawn))
	{
		if (const UArenaWeaponDefinition* Weapon = Character->GetWeaponComponent()->GetCurrentWeapon())
		{
			const float Ammo = Weapon->AmmoAttribute.IsValid()
				? ASC->GetNumericAttribute(Weapon->AmmoAttribute) : -1.0f;
			DrawTextLine(Ammo >= 0.0f
				? FString::Printf(TEXT("%s  %3.0f"), *Weapon->DisplayName.ToString(), Ammo)
				: Weapon->DisplayName.ToString(),
				Canvas->SizeX * 0.5f + 60.0f, Canvas->SizeY - 100.0f, FLinearColor::White, true);
		}
	}
}

void AArenaDebugHUD::DrawMatchInfo()
{
	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	if (!GS)
	{
		return;
	}

	// Warmup banner replaces the clock until the match goes live.
	if (GS->bWarmup)
	{
		const int32 Remaining = FMath::Max(0,
			FMath::CeilToInt(GS->WarmupEndServerTime - GS->GetServerWorldTimeSeconds()));
		DrawTextLine(FString::Printf(TEXT("WARMUP - match starts in %d"), Remaining),
			Canvas->SizeX * 0.5f, 24.0f, FLinearColor::Yellow, true, true);
		return;
	}

	// Match clock (counts down when a timelimit is set; "SD" = sudden death).
	const float Clock = GS->GetMatchClockSeconds();
	FString ClockText;
	if (GS->TimeLimitSeconds > 0 && Clock < 0.0f)
	{
		ClockText = TEXT("SUDDEN DEATH");
	}
	else
	{
		const int32 Total = FMath::Max(0, FMath::FloorToInt(FMath::Abs(Clock)));
		ClockText = FString::Printf(TEXT("%d:%02d"), Total / 60, Total % 60);
	}
	DrawTextLine(ClockText, Canvas->SizeX * 0.5f, 24.0f, FLinearColor::White, true, true);

	// Your score vs the leader (Q3 FFA rank line).
	const APlayerController* PC = GetOwningPlayerController();
	const AArenaPlayerState* MyPS = PC ? PC->GetPlayerState<AArenaPlayerState>() : nullptr;
	int32 Best = TNumericLimits<int32>::Min();
	for (const APlayerState* PS : GS->PlayerArray)
	{
		Best = FMath::Max(Best, FMath::RoundToInt(PS->GetScore()));
	}
	if (GS->bTeamGame && GS->TeamScores.Num() >= 2)
	{
		DrawTextLine(FString::Printf(TEXT("RED %d"), GS->TeamScores[0]),
			Canvas->SizeX * 0.5f - 90.0f, 48.0f, FLinearColor::Red, true);
		DrawTextLine(FString::Printf(TEXT("BLUE %d"), GS->TeamScores[1]),
			Canvas->SizeX * 0.5f + 30.0f, 48.0f, FLinearColor(0.3f, 0.5f, 1.0f), true);

		// CTF: each flag's state under its team score (states replicate).
		for (TActorIterator<AArenaFlag> It(GetWorld()); It; ++It)
		{
			const TCHAR* State =
				It->FlagState == EArenaFlagState::Home ? TEXT("HOME") :
				It->FlagState == EArenaFlagState::Carried ? TEXT("TAKEN") : TEXT("DROPPED");
			DrawTextLine(State,
				Canvas->SizeX * 0.5f + (It->TeamId == 0 ? -90.0f : 30.0f), 76.0f,
				It->TeamId == 0 ? FLinearColor::Red : FLinearColor(0.3f, 0.5f, 1.0f));
		}
	}
	else if (MyPS)
	{
		DrawTextLine(FString::Printf(TEXT("Frags %d   Leader %d%s"),
			FMath::RoundToInt(MyPS->GetScore()), Best,
			GS->FragLimit > 0 ? *FString::Printf(TEXT("   Limit %d"), GS->FragLimit) : TEXT("")),
			Canvas->SizeX * 0.5f, 48.0f, FLinearColor::Gray, false, true);
	}
}

void AArenaDebugHUD::DrawKillFeed()
{
	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	const APlayerController* PC = GetOwningPlayerController();
	if (!GS || !PC)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const FString MyName = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString();

	// Top-right feed: last 4 entries within 8s.
	float Y = 40.0f;
	int32 Shown = 0;
	for (int32 i = GS->KillFeed.Num() - 1; i >= 0 && Shown < 4; --i)
	{
		const FArenaKillFeedEntry& E = GS->KillFeed[i];
		if (Now - E.Time > 8.0f)
		{
			break;
		}
		const FString Weapon = E.ModTag.IsValid()
			? E.ModTag.ToString().Replace(TEXT("Arena.Damage.Mod."), TEXT("")) : TEXT("?");
		const FString Line = E.bSuicide
			? FString::Printf(TEXT("%s died (%s)"), *E.VictimName, *Weapon)
			: FString::Printf(TEXT("%s [%s] %s"), *E.KillerName, *Weapon, *E.VictimName);
		const bool bMine = E.KillerName == MyName || E.VictimName == MyName;
		DrawTextLine(Line, Canvas->SizeX - 420.0f, Y, bMine ? FLinearColor::Yellow : FLinearColor::White);
		Y += 22.0f;
		++Shown;
	}

	// Center frag message for your kills within 3s ("You fragged X").
	for (int32 i = GS->KillFeed.Num() - 1; i >= 0; --i)
	{
		const FArenaKillFeedEntry& E = GS->KillFeed[i];
		if (Now - E.Time > 3.0f)
		{
			break;
		}
		if (!E.bSuicide && E.KillerName == MyName)
		{
			DrawTextLine(FString::Printf(TEXT("You fragged %s"), *E.VictimName),
				Canvas->SizeX * 0.5f, Canvas->SizeY * 0.32f, FLinearColor::Yellow, true, true);
			break;
		}
	}
}

namespace
{
	TArray<AArenaPlayerState*> GetRankedPlayers(const AArenaGameState* GS)
	{
		TArray<AArenaPlayerState*> Players;
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
			{
				Players.Add(ArenaPS);
			}
		}
		Players.Sort([](const AArenaPlayerState& A, const AArenaPlayerState& B)
		{
			return A.GetScore() > B.GetScore();
		});
		return Players;
	}
}

void AArenaDebugHUD::DrawScoreboard()
{
	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	if (!GS)
	{
		return;
	}

	float Y = Canvas->SizeY * 0.25f;
	DrawTextLine(TEXT("NAME                 FRAGS   KILLS   DEATHS   PING"),
		Canvas->SizeX * 0.5f, Y, FLinearColor::Gray, false, true);
	Y += 26.0f;

	for (const AArenaPlayerState* PS : GetRankedPlayers(GS))
	{
		const FLinearColor RowColor =
			PS->TeamId == 0 ? FLinearColor::Red :
			PS->TeamId == 1 ? FLinearColor(0.3f, 0.5f, 1.0f) : FLinearColor::White;
		DrawTextLine(FString::Printf(TEXT("%-20s %5d %7d %8d %6d"),
			*PS->GetPlayerName().Left(20), FMath::RoundToInt(PS->GetScore()),
			PS->Kills, PS->Deaths, FMath::RoundToInt(PS->GetPingInMilliseconds())),
			Canvas->SizeX * 0.5f, Y, RowColor, false, true);
		Y += 22.0f;
	}
}

void AArenaDebugHUD::DrawResults()
{
	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	if (!GS)
	{
		return;
	}

	if (bUseCanvasResults)
	{
		DrawTextLine(FString::Printf(TEXT("%s WINS"), *GS->WinnerName.ToUpper()),
			Canvas->SizeX * 0.5f, Canvas->SizeY * 0.16f, FLinearColor::Yellow, true, true);
	}
	DrawScoreboard();
	if (bUseCanvasResults)
	{
		DrawTextLine(TEXT("restarting..."), Canvas->SizeX * 0.5f, Canvas->SizeY * 0.8f,
			FLinearColor::Gray, false, true);
	}
}
