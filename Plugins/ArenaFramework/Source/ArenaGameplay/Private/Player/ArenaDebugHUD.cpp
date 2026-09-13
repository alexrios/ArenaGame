// ArenaFramework

#include "Player/ArenaDebugHUD.h"
#include "Misc/App.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Player/ArenaHUDLayout.h"
#include "Engine/Font.h"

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
#include "Modes/ArenaTrainingGameMode.h"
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

void AArenaDebugHUD::DrawHudLabel(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bCenter)
{
	UFont* Font = GEngine->GetMediumFont();
	FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(X), FMath::RoundToFloat(Y)), FText::FromString(Text), Font, Color);
	Item.Scale = FVector2D(Size / FMath::Max(1.0f, float(Font->GetMaxCharHeight())));
	Item.EnableShadow(FLinearColor::Black);
	Item.bCentreX = bCenter;
	Canvas->DrawItem(Item);
}

void AArenaDebugHUD::DrawTextLine(const FString& Text, float X, float Y, const FLinearColor& Color, bool bLarge, bool bCenterX)
{
	// Existing score/feed rows have a fixed line pitch; keep their type inside it.
	const float Scale = FMath::Clamp(float(Canvas->SizeY) / 720.0f, 0.8f, 1.1f);
	DrawHudLabel(Text, X, Y, (bLarge ? 20.0f : 16.0f) * Scale, Color, bCenterX);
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
	if (!WeaponComp) return;
	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const auto& Weapons = WeaponComp->GetWeapons();
	const FArenaHUDLayout Layout = FArenaHUDLayout::Make(FVector2D(Canvas->SizeX, Canvas->SizeY),
		Settings ? Settings->HudScale : 1.0f, Weapons.Num());
	const float S = Layout.Scale;
	DrawRect(FLinearColor(0.012f, 0.02f, 0.035f, 0.94f), Layout.Inventory.Min.X, Layout.Inventory.Min.Y,
		Layout.Inventory.GetSize().X, Layout.Inventory.GetSize().Y);
	const AArenaPlayerState* ArenaPS = Pawn->GetPlayerState<AArenaPlayerState>();
	const UAbilitySystemComponent* ASC = ArenaPS ? ArenaPS->GetArenaAbilitySystemComponent() : nullptr;
	float X = Layout.Inventory.Min.X + 8 * S;
	const float Y = Layout.Inventory.Min.Y + 6 * S;
	for (const TSubclassOf<UArenaWeaponDefinition>& WeaponClass : Weapons)
	{
		const UArenaWeaponDefinition* Weapon = WeaponClass ? WeaponClass->GetDefaultObject<UArenaWeaponDefinition>() : nullptr;
		if (Weapon)
		{
			const float Ammo = Weapon->AmmoAttribute.IsValid() && ASC ? ASC->GetNumericAttribute(Weapon->AmmoAttribute) : -1;
			if (Weapon == WeaponComp->GetCurrentWeapon())
			{
				DrawRect(FLinearColor(0.04f, 0.24f, 0.36f, 1), X, Y, 44 * S, 56 * S);
				DrawRect(FLinearColor(0.1f, 0.8f, 1, 1), X, Y + 54 * S, 44 * S, 2 * S);
			}
			DrawIcon(GetCachedTexture(Weapon->Icon.ToString()), X + 4 * S, Y, 36 * S,
				Ammo == 0 ? FLinearColor(0.35f, 0.35f, 0.35f, 1) : FLinearColor::White);
			DrawHudLabel(Ammo >= 0 ? FString::Printf(TEXT("%.0f"), Ammo) : TEXT("--"), X + 22 * S, Y + 36 * S,
				18 * S, Ammo == 0 ? FLinearColor(1, 0.5f, 0.2f) : FLinearColor::White, true);
		}
		X += 48 * S;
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

	if (const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get(); Settings && Settings->bShowFrameStats)
	{
		SmoothedFrameMs = FMath::Lerp(SmoothedFrameMs, float(FApp::GetDeltaTime() * 1000.0), 0.08f);
		DrawRect(FLinearColor(0.01f, 0.02f, 0.035f, 0.85f), 12, 12, 180, 26);
		DrawHudLabel(FString::Printf(TEXT("%.0f FPS  |  %.1f ms"), 1000.0f / FMath::Max(SmoothedFrameMs, 0.01f), SmoothedFrameMs), 20, 16, 16, FLinearColor(0.65f, 0.9f, 1));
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
	DrawCrosshair();
	DrawWeaponBar(Pawn);
	const AArenaCharacter* Character = Cast<AArenaCharacter>(Pawn);
	const UArenaWeaponComponent* Weapons = Character ? Character->GetWeaponComponent() : nullptr;
	const UArenaWeaponDefinition* Weapon = Weapons ? Weapons->GetCurrentWeapon() : nullptr;
	const UArenaGameUserSettings* Settings = UArenaGameUserSettings::Get();
	const FArenaHUDLayout Layout = FArenaHUDLayout::Make(FVector2D(Canvas->SizeX, Canvas->SizeY),
		Settings ? Settings->HudScale : 1.0f, Weapons ? Weapons->GetWeapons().Num() : 0);
	const float S = Layout.Scale;
	const bool bTraining = GetWorld()->GetMapName().Contains(TEXT("MovementGym"));
	if (bTraining || (Settings && Settings->bShowMovementMetrics))
	{
		const FVector Velocity = Pawn->GetVelocity();
		DrawHudLabel(FString::Printf(TEXT("%.0f ups   vertical %+.0f"), Velocity.Size2D() / 3.125f, Velocity.Z / 3.125f),
			Layout.Inventory.Min.X, Layout.Inventory.Min.Y - 26 * S, 18 * S, FLinearColor(0.7f, 0.9f, 1));
	}
	if (bTraining && Character && !bShowScoreboard)
	{
		const float Speed = Pawn->GetVelocity().Size2D() / 3.125f;
		TrainingPeakSpeed = FMath::Max(TrainingPeakSpeed, Speed);
		const auto* Movement = Character->GetArenaMovementComponent();
		const bool bAir = Movement && Movement->IsFalling();
		if (bAir && !bTrainingWasAir) TrainingTakeoffSpeed = Speed;
		if (!bAir && bTrainingWasAir) TrainingLandingGain = Speed - TrainingTakeoffSpeed;
		bTrainingWasAir = bAir;
		const float Width = FMath::Min(420.f, Canvas->SizeX - 24.f);
		DrawRect(FLinearColor(.012f,.02f,.035f,.9f),12,52,Width,108);
		DrawHudLabel(TEXT("MOVEMENT LAB"),22,60,16,FLinearColor(.4f,.85f,1));
		DrawHudLabel(FString::Printf(TEXT("Peak %.0f ups   Last jump %+.0f ups"),TrainingPeakSpeed,TrainingLandingGain),22,84,16,FLinearColor::White);
		const FString Hint = bAir ? TEXT("Strafe and turn smoothly to gain speed.") : TEXT("Build speed, jump, then alternate strafes.");
		DrawHudLabel(FitHudText(Hint,Width-20,14),22,108,14,FLinearColor(.8f,.87f,.95f));
		DrawHudLabel(FString::Printf(TEXT("Jump buffer: %d ms  |  Settings > Video & comfort"),Settings ? Settings->JumpBufferMilliseconds : 0),22,132,14,FLinearColor(.8f,.87f,.95f));
	}
	if (GetWorld()->GetTimeSeconds() - LastHitConfirmTime < 0.2f)
	{
		const float CX = Canvas->SizeX * 0.5f, CY = Canvas->SizeY * 0.5f;
		for (const FVector2D& Dir : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
			Draw2DLine(CX + Dir.X * 8, CY + Dir.Y * 8, CX + Dir.X * 16, CY + Dir.Y * 16, FColor::Red);
	}
	const AArenaPlayerState* ArenaPS = Pawn->GetPlayerState<AArenaPlayerState>();
	const UAbilitySystemComponent* ASC = ArenaPS ? ArenaPS->GetArenaAbilitySystemComponent() : nullptr;
	if (!ASC) return;
	const float Health = ASC->GetNumericAttribute(UArenaHealthSet::GetHealthAttribute());
	const float Armor = ASC->GetNumericAttribute(UArenaHealthSet::GetArmorAttribute());
	const float Ammo = Weapon && Weapon->AmmoAttribute.IsValid() ? ASC->GetNumericAttribute(Weapon->AmmoAttribute) : -1;
	const FLinearColor HealthColor = Health < 25 ? FLinearColor(1, 0.2f, 0.12f) : Health < 50 ? FLinearColor::Yellow : FLinearColor::White;
	DrawRect(FLinearColor(0.012f, 0.02f, 0.035f, 0.94f), Layout.Status.Min.X, Layout.Status.Min.Y,
		Layout.Status.GetSize().X, Layout.Status.GetSize().Y);
	const float X = Layout.Status.Min.X, Y = Layout.Status.Min.Y;
	const FString Labels[] = {TEXT("HEALTH"), TEXT("ARMOR"), Weapon ? Weapon->DisplayName.ToString() : TEXT("AMMO")};
	const FString Values[] = {FString::Printf(TEXT("%.0f"), Health), FString::Printf(TEXT("%.0f"), Armor),
		Ammo >= 0 ? FString::Printf(TEXT("%.0f"), Ammo) : TEXT("--")};
	UTexture2D* Icons[] = {GetCachedTexture(TEXT("/Game/Arena/OA/UI/Icons/T_Icon_H_Medium.T_Icon_H_Medium")),
		GetCachedTexture(TEXT("/Game/Arena/OA/UI/Icons/T_Icon_AR_Yellow.T_Icon_AR_Yellow")),
		Weapon ? GetCachedTexture(Weapon->Icon.ToString()) : nullptr};
	for (int32 i = 0; i < 3; ++i)
	{
		const float CellX = X + (12 + i * 166) * S;
		DrawHudLabel(Labels[i], CellX, Y + 8 * S, 14 * S, FLinearColor(0.8f, 0.87f, 0.95f));
		DrawIcon(Icons[i], CellX, Y + 34 * S, 28 * S);
		DrawHudLabel(Values[i], CellX + 40 * S, Y + 28 * S, 32 * S, i == 0 ? HealthColor : FLinearColor::White);
	}
}

void AArenaDebugHUD::DrawMatchInfo()
{
	if (const auto* Training=GetWorld()->GetAuthGameMode<AArenaTrainingGameMode>())
	{
		DrawTextLine(TEXT("TRAINING CENTER"), Canvas->SizeX*.5f, 24.f, FLinearColor(.4f,.85f,1.f), true, true);
		DrawTextLine(FString::Printf(TEXT("Damage %.0f   Targets %d   |   Supplies refill automatically"),Training->TotalDamage,Training->TargetsDestroyed), Canvas->SizeX*.5f,48.f,FLinearColor::White,false,true);
		return;
	}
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

FString AArenaDebugHUD::FitHudText(const FString& Text, float Width, float Size) const
{
	UFont* Font = GEngine->GetMediumFont();
	const float Scale = Size / FMath::Max(1.0f, float(Font->GetMaxCharHeight()));
	const auto Fits = [this, Font, Scale, Width](const FString& Value)
	{
		float X, Y; UCanvas::StrLen(Font, Value, X, Y, false, Canvas->Canvas);
		return X * Scale <= Width;
	};
	if (Fits(Text)) return Text;
	const FString Ellipsis(TEXT("…"));
	if (!Fits(Ellipsis)) return FString();
	int32 Low = 0, High = Text.Len();
	while (Low < High)
	{
		const int32 Mid = (Low + High + 1) / 2;
		if (Fits(Text.Left(Mid) + Ellipsis)) Low = Mid; else High = Mid - 1;
	}
	return Text.Left(Low) + Ellipsis;
}

void AArenaDebugHUD::DrawKillFeed()
{
	const AArenaGameState* GS = GetWorld()->GetGameState<AArenaGameState>();
	const APlayerController* PC = GetOwningPlayerController();
	if (!GS || !PC) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const FString MyName = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString();
	const float Scale = FMath::Clamp(float(Canvas->SizeY) / 720.0f, 0.8f, 1.1f);
	const float FontSize = 16.0f * Scale;
	const float Width = FMath::Min(float(Canvas->SizeX) - 32.0f, FMath::Clamp(Canvas->SizeX * 0.42f, 250.0f, 520.0f));
	const float X = Canvas->SizeX - Width - 16.0f;
	const float InnerWidth = Width - 20.0f * Scale;
	float Y = FMath::Max(96.0f, 96.0f * Scale); // leave room for CTF flag status at y=76
	int32 Shown = 0;
	for (int32 i = GS->KillFeed.Num() - 1; i >= 0 && Shown < 4; --i)
	{
		const FArenaKillFeedEntry& E = GS->KillFeed[i];
		if (Now - E.Time > 8.0f) break;
		const FString Weapon = FitHudText(E.ModTag.IsValid()
			? E.ModTag.ToString().Replace(TEXT("Arena.Damage.Mod."), TEXT("")) : TEXT("?"), InnerWidth * 0.26f, FontSize);
		const float NameWidth = InnerWidth * (E.bSuicide ? 0.52f : 0.32f);
		const FString Victim = FitHudText(E.VictimName, NameWidth, FontSize);
		const FString Killer = FitHudText(E.KillerName, NameWidth, FontSize);
		// Match/CTF announcements use an empty killer and damage tag in this feed.
		const bool bAnnouncement = E.bSuicide && E.KillerName.IsEmpty() && !E.ModTag.IsValid();
		const FString Line = bAnnouncement ? E.VictimName : E.bSuicide ? FString::Printf(TEXT("%s died (%s)"), *Victim, *Weapon)
			: FString::Printf(TEXT("%s [%s] %s"), *Killer, *Weapon, *Victim);
		const bool bMine = E.KillerName == MyName || E.VictimName == MyName;
		DrawRect(FLinearColor(0.012f, 0.02f, 0.035f, 0.94f), X, Y - 4 * Scale, Width, 26 * Scale);
		DrawRect(bMine ? FLinearColor(1, 0.65f, 0.12f) : FLinearColor(0.1f, 0.6f, 0.9f), X, Y - 4 * Scale, 3 * Scale, 26 * Scale);
		DrawHudLabel(FitHudText(Line, InnerWidth, FontSize), X + 10 * Scale, Y, FontSize, FLinearColor(0.93f, 0.96f, 1));
		Y += 28 * Scale;
		++Shown;
	}
	for (int32 i = GS->KillFeed.Num() - 1; i >= 0; --i)
	{
		const FArenaKillFeedEntry& E = GS->KillFeed[i];
		if (Now - E.Time > 3.0f) break;
		if (!E.bSuicide && E.KillerName == MyName)
		{
			const FString Message = FitHudText(FString::Printf(TEXT("You fragged %s"), *E.VictimName), Canvas->SizeX - 48.0f, 20 * Scale);
			DrawHudLabel(Message, Canvas->SizeX * 0.5f, Canvas->SizeY * 0.32f, 20 * Scale, FLinearColor::Yellow, true);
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
