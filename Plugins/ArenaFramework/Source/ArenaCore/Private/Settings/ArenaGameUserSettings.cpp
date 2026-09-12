// ArenaFramework

#include "Settings/ArenaGameUserSettings.h"

#include "Engine/Engine.h"

UArenaGameUserSettings* UArenaGameUserSettings::Get()
{
	return GEngine ? Cast<UArenaGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UArenaGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	FieldOfView = DefaultFieldOfView;
	MouseSensitivity = DefaultMouseSensitivity;
	HudScale = 1.0f;
	bShowMovementMetrics = false;
}
