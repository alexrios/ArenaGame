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

	// 0 = Competitive, 1 = Balanced, 2 = Quality. All retain the same gameplay visibility.
	UPROPERTY(Config) int32 GraphicsPreset = 1;
	UPROPERTY(Config) int32 AntiAliasingMethod = 4;
	UPROPERTY(Config) bool bMotionBlur = false;
	UPROPERTY(Config) bool bShowFrameStats = false;
	UPROPERTY(Config) float WeaponMotionScale = 0.65f;
	UPROPERTY(Config) float MusicVolume = 0.25f;
	UPROPERTY(Config) int32 JumpBufferMilliseconds = 0;

	void SetArenaGraphicsPreset(int32 Preset);
	virtual void ApplyNonResolutionSettings() override;
	virtual void ValidateSettings() override;
    virtual void LoadSettings(bool bForceReload = false) override;
    UPROPERTY(Config) bool bVideoModePending = false;
    UPROPERTY(Config) int32 GraphicsSettingsVersion = 0;
	virtual void SetToDefaults() override;
};
