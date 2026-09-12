// ArenaFramework

#pragma once

#include "GameFramework/GameUserSettings.h"
#include "ArenaGameUserSettings.generated.h"

/**
 * Per-user gameplay settings persisted to GameUserSettings.ini (key rebinds
 * live separately in the EnhancedInputUserSettings save). Registered via
 * GameUserSettingsClassName in DefaultEngine.ini.
 */
UCLASS()
class ARENACORE_API UArenaGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float DefaultFieldOfView = 90.0f;
	static constexpr float DefaultMouseSensitivity = 1.0f;

	// Null until GEngine exists (or if DefaultEngine.ini stops naming this class).
	static UArenaGameUserSettings* Get();

	// Horizontal FOV of the first-person camera, degrees.
	UPROPERTY(Config)
	float FieldOfView = DefaultFieldOfView;

	// Multiplier on raw mouse delta before AddControllerYaw/PitchInput.
	UPROPERTY(Config)
	float MouseSensitivity = DefaultMouseSensitivity;

	// OA body model key (see Tools/stage_oa_assets.py PLAYER_MODELS) - sent
	// to the server on possess (AArenaPlayerController::ServerSetCharacterModel).
	UPROPERTY(Config)
	FString PlayerModel = TEXT("sarge");

	// Index into the 10 OA crosshairs (T_Crosshair_A..J, Tools/stage_oa_assets.py TEXTURES2D).
	UPROPERTY(Config)
	int32 CrosshairIndex = 0;

	// Status and inventory size, bounded by the space available beside the weapon.
	UPROPERTY(Config)
	float HudScale = 1.0f;

	UPROPERTY(Config)
	bool bShowMovementMetrics = false;

	virtual void SetToDefaults() override;
};
