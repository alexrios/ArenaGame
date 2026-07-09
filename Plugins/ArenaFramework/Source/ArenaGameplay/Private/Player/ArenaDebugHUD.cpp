// ArenaFramework

#include "Player/ArenaDebugHUD.h"

#include "Abilities/ArenaAbilitySystemComponent.h"
#include "Attributes/ArenaHealthSet.h"
#include "Data/ArenaWeaponDefinition.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Modes/ArenaFlag.h"
#include "GameFramework/GameMode.h"
#include "GameFramework/Pawn.h"
#include "Modes/ArenaGameState.h"
#include "Player/ArenaCharacter.h"
#include "Player/ArenaPlayerState.h"
#include "Settings/ArenaGameUserSettings.h"
#include "Weapons/ArenaWeaponComponent.h"

namespace
{
	FString CapitalizeModel(FName Model)
	{
		FString S = Model.ToString().ToLower();
		if (!S.IsEmpty())
		{
			S[0] = FChar::ToUpper(S[0]);
		}
		return S;
	}
}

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

UTexture2D* AArenaDebugHUD::GetCachedTexture(const FString& AssetPath)
{
	if (TObjectPtr<UTexture2D>* Found = TextureCache.Find(AssetPath))
	{
		return *Found;
	}
	UTexture2D* Loaded = Cast<UTexture2D>(FSoftObjectPath(AssetPath).TryLoad());
	TextureCache.Add(AssetPath, Loaded);
	return Loaded;
}

void AArenaDebugHUD::DrawIcon(UTexture2D* Texture, float X, float Y, float Size, const FLinearColor& Tint)
{
	if (Texture && Canvas)
	{
		Canvas->K2_DrawTexture(Texture, FVector2D(X, Y), FVector2D(Size, Size), FVector2D::ZeroVector,
			FVector2D::UnitVector, Tint);
	}
}

void AArenaDebugHUD::DrawCrosshair()
{
	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const int32 Index = Settings ? FMath::Clamp(Settings->CrosshairIndex, 0, 9) : 0;
	const TCHAR Letter = TCHAR('a' + Index);
	UTexture2D* Crosshair = GetCachedTexture(
		FString::Printf(TEXT("/Game/Arena/OA/UI/Crosshairs/T_Crosshair_%c.T_Crosshair_%c"),
			FChar::ToUpper(Letter), FChar::ToUpper(Letter)));
	if (Crosshair)
	{
		DrawIcon(Crosshair, Canvas->SizeX * 0.5f - 16.0f, Canvas->SizeY * 0.5f - 16.0f, 32.0f);
	}
	else
	{
		// Fallback while icons aren't imported yet (pre-S0-import checkouts).
		DrawRect(FLinearColor::White, Canvas->SizeX * 0.5f - 2.0f, Canvas->SizeY * 0.5f - 2.0f, 4.0f, 4.0f);
	}
}

void AArenaDebugHUD::DrawWeaponBar(const APawn* Pawn)
{
	const AArenaCharacter* Character = Cast<AArenaCharacter>(Pawn);
	const UArenaWeaponComponent* WeaponComp = Character ? Character->GetWeaponComponent() : nullptr;
	if (!WeaponComp)
	{
		return;
	}
	const AArenaPlayerState* ArenaPS = Pawn->GetPlayerState<AArenaPlayerState>();
	const UAbilitySystemComponent* ASC = ArenaPS ? ArenaPS->GetArenaAbilitySystemComponent() : nullptr;
	const UArenaWeaponDefinition* Current = WeaponComp->GetCurrentWeapon();

	const TArray<TSubclassOf<UArenaWeaponDefinition>>& Weapons = WeaponComp->GetWeapons();
	const float IconSize = 36.0f;
	const float Spacing = 44.0f;
	const float TotalWidth = Weapons.Num() * Spacing;
	float X = Canvas->SizeX - 40.0f - TotalWidth;
	const float Y = Canvas->SizeY - 150.0f;

	UTexture2D* SelectTex = GetCachedTexture(TEXT("/Game/Arena/OA/UI/HUD/T_Select.T_Select"));

	for (const TSubclassOf<UArenaWeaponDefinition>& WeaponClass : Weapons)
	{
		const UArenaWeaponDefinition* Weapon = WeaponClass ? WeaponClass->GetDefaultObject<UArenaWeaponDefinition>() : nullptr;
		if (!Weapon)
		{
			X += Spacing;
			continue;
		}
		if (Weapon == Current && SelectTex)
		{
			DrawIcon(SelectTex, X - 4.0f, Y - 4.0f, IconSize + 8.0f);
		}
		if (UTexture2D* Icon = GetCachedTexture(Weapon->Icon.ToString()))
		{
			DrawIcon(Icon, X, Y, IconSize);
		}
		if (Weapon->AmmoAttribute.IsValid() && ASC)
		{
			const float Ammo = ASC->GetNumericAttribute(Weapon->AmmoAttribute);
			DrawTextLine(FString::Printf(TEXT("%.0f"), Ammo), X + IconSize * 0.5f, Y + IconSize + 2.0f,
				FLinearColor::White, false, true);
		}
		X += Spacing;
	}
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
	else if (!bPostMatch)
	{
		// Duel: a queued (non-active) player has no pawn and nothing else on
		// screen explains why - DuelQueueIndex only gets set by
		// AArenaDuelGameMode::RestartPlayer, so this is mode-agnostic (stays
		// -1, the default, in every other game mode).
		const AArenaPlayerState* ArenaPS = GetOwningPlayerController()
			? GetOwningPlayerController()->GetPlayerState<AArenaPlayerState>() : nullptr;
		if (ArenaPS && ArenaPS->DuelQueueIndex >= 0)
		{
			DrawTextLine(FString::Printf(TEXT("Spectating - queue slot #%d"), ArenaPS->DuelQueueIndex + 1),
				Canvas->SizeX * 0.5f, Canvas->SizeY * 0.5f, FLinearColor::White, true, true);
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

	DrawCrosshair();
	DrawWeaponBar(Pawn);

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

	if (UTexture2D* HealthIcon = GetCachedTexture(TEXT("/Game/Arena/OA/UI/Icons/T_Icon_H_Medium.T_Icon_H_Medium")))
	{
		DrawIcon(HealthIcon, Canvas->SizeX * 0.5f - 230.0f, Canvas->SizeY - 104.0f, 28.0f, HealthColor);
	}
	if (UTexture2D* ArmorIcon = GetCachedTexture(TEXT("/Game/Arena/OA/UI/Icons/T_Icon_AR_Yellow.T_Icon_AR_Yellow")))
	{
		DrawIcon(ArmorIcon, Canvas->SizeX * 0.5f - 40.0f, Canvas->SizeY - 104.0f, 28.0f);
	}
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

		const FString Suffix = PS->TeamId == 0 ? TEXT("_Red") : PS->TeamId == 1 ? TEXT("_Blue") : TEXT("");
		const FString ModelName = CapitalizeModel(PS->CharacterModel);
		const FString PortraitName = FString::Printf(TEXT("T_Portrait_%s%s"), *ModelName, *Suffix);
		if (UTexture2D* Portrait = GetCachedTexture(
			FString::Printf(TEXT("/Game/Arena/OA/UI/Portraits/%s.%s"), *PortraitName, *PortraitName)))
		{
			DrawIcon(Portrait, Canvas->SizeX * 0.5f - 280.0f, Y - 2.0f, 24.0f);
		}

		DrawTextLine(FString::Printf(TEXT("%-20s %5d %7d %8d %6d"),
			*PS->GetPlayerName().Left(20), FMath::RoundToInt(PS->GetScore()),
			PS->Kills, PS->Deaths, FMath::RoundToInt(PS->GetPingInMilliseconds())),
			Canvas->SizeX * 0.5f, Y, RowColor, false, true);
		Y += 26.0f;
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
