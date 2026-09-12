// ArenaFramework
#include "Player/ArenaHUDLayout.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaHUDLayoutTest, "Arena.Visuals.HUDLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaHUDLayoutTest::RunTest(const FString& Parameters)
{
	for (const FVector2D View : {FVector2D(640,480), FVector2D(1280,720), FVector2D(1920,1080), FVector2D(2560,1080), FVector2D(3840,2160)})
	for (float Size : {0.8f, 1.0f, 1.3f})
	for (int32 Count : {1, 2, 8, 9})
	{
		const FArenaHUDLayout L = FArenaHUDLayout::Make(View, Size, Count);
		TestTrue(TEXT("status stays in viewport"), L.Status.Min.X >= 0 && L.Status.Min.Y >= 0 && L.Status.Max.Y <= View.Y);
		TestTrue(TEXT("inventory stays in viewport"), L.Inventory.Min.X >= 0 && L.Inventory.Min.Y >= 0);
		TestTrue(TEXT("HUD leaves weapon area clear"), FMath::Max(L.Status.Max.X,L.Inventory.Max.X) <= View.X * 0.58 + 0.1);
		TestTrue(TEXT("inventory and status do not overlap"), L.Inventory.Max.Y < L.Status.Min.Y);
		TestTrue(TEXT("all inventory slots fit"), Count * 48 * L.Scale <= L.Inventory.GetSize().X);
	}
	return true;
}
#endif
