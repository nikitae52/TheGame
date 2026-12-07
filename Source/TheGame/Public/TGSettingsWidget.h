#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/ComboBoxString.h"
#include "TGGameUserSettings.h"
#include "TGSettingsWidget.generated.h"

class UCanvasPanel;
class UMaterialInterface;
class UProgressBar;
class USlider;
class UTextBlock;
class UTexture2D;
class UWidget;

UCLASS()
class THEGAME_API UTGSettingsWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    explicit UTGSettingsWidget(const FObjectInitializer& Initializer);
    FSimpleDelegate OnClosed;
    void FocusControls();

protected:
    virtual void NativeOnInitialized() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    enum class EArt : uint8
    {
        Frame, Title, Sapphire, Row, Field, Action, HorizontalDivider, VerticalDivider,
        VolumeKnob, WindowMode, Resolution, Quality, Volume, Language, Arrow, Info, Count
    };

    UTexture2D* Texture(EArt Key) const { return Artwork[static_cast<int32>(Key)]; }
    UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color, FName Name = NAME_None);
    void BuildFrame(UCanvasPanel& Window);
    void AddRow(UCanvasPanel& Window, float Top, const FText& Label, EArt Icon, UWidget& Control);
    UWidget* BuildVolumeControl();
    UComboBoxString* MakeCombo(FName Name);
    void DiscoverResolutions();
    void RefreshControls(const FTGSettingsValues& Values);

    UFUNCTION() UWidget* MakeOptionWidget(FString Option);
    UFUNCTION() void UpdateWindowMode(FString Option, ESelectInfo::Type SelectionType);
    UFUNCTION() void UpdateVolume(float Value);
    UFUNCTION() void Apply();
    UFUNCTION() void Reset();
    UFUNCTION() void Close();

    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Artwork;
    UPROPERTY() TObjectPtr<UMaterialInterface> LeatherMaterial;
    UPROPERTY() TObjectPtr<UFont> TextFont;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> WindowMode;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> Resolution;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> Quality;
    UPROPERTY(Transient) TObjectPtr<USlider> Volume;
    UPROPERTY(Transient) TObjectPtr<UProgressBar> VolumeFill;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> Language;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeText;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanel> ResolutionHelp;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;

    TMap<FString, FText> OptionLabels;
    TArray<FIntPoint> Resolutions;
};
