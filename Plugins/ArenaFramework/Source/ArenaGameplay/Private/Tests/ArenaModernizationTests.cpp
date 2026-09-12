// ArenaFramework
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Player/ArenaCharacter.h"
#include "Movement/ArenaCharacterMovementComponent.h"
#include "Settings/ArenaGameUserSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaMovementReplayTest,"Arena.Network.MovementReplay",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaMovementReplayTest::RunTest(const FString&)
{
 UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
 AArenaCharacter* Character=World->SpawnActor<AArenaCharacter>();
 if (!TestNotNull(TEXT("test character"),Character)) { World->DestroyWorld(false); return false; }
 auto* Move=Character->GetArenaMovementComponent();
 Move->SetMovementMode(MOVE_Falling);
 FSavedMove_Arena Saved; Saved.FrictionRemaining=.12f; Saved.LandingRemaining=.2f;
 Saved.BufferRemaining=.08f; Saved.SpeedMultiplier=1.3f;
 Saved.PrepMoveFor(Character);
 Move->UpdateCharacterStateBeforeMovement(.04f);
 FArenaMoveResponse Response; FClientAdjustment Adjustment; Adjustment.bAckGoodMove=false;
 Response.ServerFillResponseData(*Move,Adjustment);
 TestEqual(TEXT("friction advances by simulation dt"),Response.FrictionRemaining,.08f,.0001f);
 TestEqual(TEXT("landing advances by simulation dt"),Response.LandingRemaining,.16f,.0001f);
 TestEqual(TEXT("server correction carries haste"),Response.SpeedMultiplier,1.3f);
 Saved.PrepMoveFor(Character);
 Move->UpdateCharacterStateBeforeMovement(.04f);
 FArenaMoveResponse Replayed;Replayed.ServerFillResponseData(*Move,Adjustment);
 TestEqual(TEXT("replay produces the same timer"),Replayed.FrictionRemaining,Response.FrictionRemaining,.0001f);
 FSavedMovePtr Next(new FSavedMove_Arena());
 TestFalse(TEXT("active timer moves cannot combine"),Saved.CanCombineWith(Next,Character,.125f));
 Character->Jump(); Move->JumpInputBufferRemaining=.08f;
 Character->ClearJumpInput(.02f);
 TestTrue(TEXT("early press survives one falling frame"),Character->bPressedJump);
 Character->ClearJumpInput(.08f);
 TestFalse(TEXT("expired press cannot trigger a later landing"),Character->bPressedJump);
 Move->JumpInputBufferRemaining=0; Character->Jump(); Character->ClearJumpInput(.02f);
 TestFalse(TEXT("classic mode retains native single-frame input"),Character->bPressedJump);
 World->DestroyWorld(false);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGraphicsProfilesTest,"Arena.Graphics.Profiles",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaGraphicsProfilesTest::RunTest(const FString&)
{
 auto* Settings=NewObject<UArenaGameUserSettings>();
 Settings->SetToDefaults();
 TestEqual(TEXT("default frame budget is 120 fps"),Settings->GetFrameRateLimit(),120.f);
 TestFalse(TEXT("blur is opt-in"),Settings->bMotionBlur);
 TestEqual(TEXT("jump assist is opt-in"),Settings->JumpBufferMilliseconds,0);
 Settings->SetArenaGraphicsPreset(2);
 TestEqual(TEXT("quality enables scalable GI"),Settings->GetGlobalIlluminationQuality(),2);
 TestEqual(TEXT("quality uses TSR"),Settings->AntiAliasingMethod,4);
 Settings->SetArenaGraphicsPreset(0);
 TestEqual(TEXT("competitive disables GI cost"),Settings->GetGlobalIlluminationQuality(),0);
 TestEqual(TEXT("competitive retains readable textures"),Settings->GetTextureQuality(),2);
 TestEqual(TEXT("competitive uses TAA"),Settings->AntiAliasingMethod,2);
 Settings->SetArenaGraphicsPreset(99);
 TestEqual(TEXT("preset range is bounded"),Settings->GraphicsPreset,2);
 return true;
}
#endif
