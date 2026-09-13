// ArenaFramework
#include "Settings/ArenaGameUserSettings.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

UArenaGameUserSettings* UArenaGameUserSettings::Get()
{
    return GEngine ? Cast<UArenaGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UArenaGameUserSettings::SetArenaGraphicsPreset(int32 Preset)
{
    GraphicsPreset = FMath::Clamp(Preset, 0, 2);
    SetOverallScalabilityLevel(GraphicsPreset + 1);
    SetResolutionScaleValueEx(100.f);
    SetTextureQuality(GraphicsPreset == 2 ? 3 : 2);
    SetGlobalIlluminationQuality(GraphicsPreset == 2 ? 2 : 0);
    SetReflectionQuality(GraphicsPreset == 2 ? 2 : 1);
    AntiAliasingMethod = GraphicsPreset == 0 ? 2 : 4;
    bMotionBlur = false;
}

void UArenaGameUserSettings::ValidateSettings()
{
    Super::ValidateSettings();
    GraphicsPreset = FMath::Clamp(GraphicsPreset, 0, 2);
    AntiAliasingMethod = AntiAliasingMethod == 1 || AntiAliasingMethod == 2 ? AntiAliasingMethod : 4;
    WeaponMotionScale = FMath::Clamp(WeaponMotionScale, 0.0f, 1.0f);
    MusicVolume = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
    JumpBufferMilliseconds = FMath::Clamp(JumpBufferMilliseconds, 0, 100);
}

void UArenaGameUserSettings::ApplyNonResolutionSettings()
{
    Super::ApplyNonResolutionSettings();
    auto Set = [](const TCHAR* Name, int32 Value)
    {
        if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
            Var->Set(Value, ECVF_SetByGameOverride);
    };
    Set(TEXT("r.AntiAliasingMethod"), AntiAliasingMethod);
    Set(TEXT("r.MotionBlurQuality"), bMotionBlur ? 3 : 0);
    Set(TEXT("r.DefaultFeature.MotionBlur"), bMotionBlur ? 1 : 0);
    Set(TEXT("r.DynamicGlobalIlluminationMethod"), GraphicsPreset == 2 ? 1 : 0);
    Set(TEXT("r.ReflectionMethod"), GraphicsPreset == 2 ? 1 : 2);
    // Match the shadow method to the preset on every apply, including leaving Quality.
    // Unreal retains conventional shadows on RHIs without virtual shadow map support.
    Set(TEXT("r.Shadow.Virtual.Enable"), GraphicsPreset == 2 ? 1 : 0);
    // Fixed exposure and unobstructed sightlines are authored consistently in every preset.
}

void UArenaGameUserSettings::SetToDefaults()
{
    Super::SetToDefaults();
    FieldOfView = DefaultFieldOfView;
    MouseSensitivity = DefaultMouseSensitivity;
    HudScale = 1.0f;
    bShowMovementMetrics = false;
    WeaponMotionScale = 0.65f;
    MusicVolume = 0.25f;
    JumpBufferMilliseconds = 0;
    bShowFrameStats = false;
    SetArenaGraphicsPreset(1);
    SetFrameRateLimit(120.0f);
    SetVSyncEnabled(false);
}

void UArenaGameUserSettings::LoadSettings(bool bForceReload)
{
    Super::LoadSettings(bForceReload);
    if (GraphicsSettingsVersion < 1)
    {
        // Older installs had engine scalability values with no matching named preset.
        SetArenaGraphicsPreset(GraphicsPreset); GraphicsSettingsVersion=1; SaveSettings();
    }
    // Recover the last confirmed mode even if the game closed during the countdown.
    if (bVideoModePending)
    {
        RevertVideoMode(); bVideoModePending=false; SaveSettings();
    }
}
