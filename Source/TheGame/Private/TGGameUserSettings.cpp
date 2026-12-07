#include "TGGameUserSettings.h"

#include "AudioDevice.h"
#include "Engine/World.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"

UTGGameUserSettings* UTGGameUserSettings::Get()
{
    return Cast<UTGGameUserSettings>(UGameUserSettings::GetGameUserSettings());
}

void UTGGameUserSettings::SetToDefaults()
{
    Super::SetToDefaults();
    const FTGSettingsValues Defaults;
    SetScreenResolution(Defaults.Resolution);
    SetFullscreenMode(Defaults.WindowMode);
    GraphicsQuality = Defaults.Quality;
    SetOverallScalabilityLevel(GraphicsQuality);
    MasterVolumePercent = Defaults.Volume;
    InterfaceCulture = Defaults.Culture;
    ConfirmVideoMode();
}

FTGSettingsValues UTGGameUserSettings::GetValues() const
{
    FTGSettingsValues Values;
    Values.Resolution = GetScreenResolution();
    Values.WindowMode = GetFullscreenMode();
    const int32 OverallQuality = GetOverallScalabilityLevel();
    Values.Quality = OverallQuality == INDEX_NONE ? GetViewDistanceQuality() : OverallQuality;
    Values.Quality = FMath::Clamp(Values.Quality, 0, 3);
    Values.Volume = FMath::Clamp(MasterVolumePercent, 0, 100);
    Values.Culture = InterfaceCulture == TEXT("en") ? TEXT("en") : TEXT("uk");
    return Values;
}

void UTGGameUserSettings::ApplyValues(const FTGSettingsValues& Values, UWorld* World)
{
    SetFullscreenMode(Values.WindowMode);
    SetScreenResolution(Values.Resolution);
    GraphicsQuality = FMath::Clamp(Values.Quality, 0, 3);
    SetOverallScalabilityLevel(GraphicsQuality);
    MasterVolumePercent = FMath::Clamp(Values.Volume, 0, 100);
    InterfaceCulture = Values.Culture == TEXT("en") ? TEXT("en") : TEXT("uk");
    ConfirmVideoMode();

    ApplySettings(false); // The engine also saves the video and scalability settings here.
    if (World)
    {
        ApplyMasterVolume(*World);
    }
    ApplyCulture();
    SaveSettings();
}

void UTGGameUserSettings::RestoreRuntimePreferences()
{
    // PIE has its own engine scalability state. Restore the game's saved preset for the game session.
    SetOverallScalabilityLevel(FMath::Clamp(GraphicsQuality, 0, 3));
    ApplyNonResolutionSettings();
    ApplyCulture();
}

void UTGGameUserSettings::ApplyMasterVolume(UWorld& World) const
{
    if (FAudioDeviceHandle Device = World.GetAudioDevice(); Device.IsValid())
    {
        Device->SetTransientPrimaryVolume(FMath::Clamp(MasterVolumePercent, 0, 100) / 100.0f);
    }
}

void UTGGameUserSettings::ApplyCulture() const
{
    const FString Culture = InterfaceCulture == TEXT("en") ? TEXT("en") : TEXT("uk");
    FInternationalization::Get().SetCurrentCulture(Culture);
#if WITH_EDITOR
    if (GIsEditor)
    {
        FTextLocalizationManager::Get().EnableGameLocalizationPreview(Culture);
    }
#endif
    FTextLocalizationManager::Get().WaitForAsyncTasks();
}
