#pragma once

#include "GameFramework/GameUserSettings.h"
#include "TGGameUserSettings.generated.h"

struct FTGSettingsValues
{
    FIntPoint Resolution{1920, 1080};
    EWindowMode::Type WindowMode = EWindowMode::WindowedFullscreen;
    int32 Quality = 2;
    int32 Volume = 100;
    FString Culture = TEXT("uk");
};

UCLASS(Config=GameUserSettings)
class THEGAME_API UTGGameUserSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:
    static UTGGameUserSettings* Get();
    virtual void SetToDefaults() override;
    FTGSettingsValues GetValues() const;
    void ApplyValues(const FTGSettingsValues& Values, UWorld* World);
    void ApplyMasterVolume(UWorld& World) const;
    void RestoreRuntimePreferences();

private:
    void ApplyCulture() const;

    UPROPERTY(Config)
    int32 GraphicsQuality = 2;

    UPROPERTY(Config)
    int32 MasterVolumePercent = 100;

    UPROPERTY(Config)
    FString InterfaceCulture = TEXT("uk");
};
