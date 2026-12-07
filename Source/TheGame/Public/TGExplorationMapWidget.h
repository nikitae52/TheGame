#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGExplorationMapWidget.generated.h"

class ASceneCapture2D;
class UButton;
class UCanvasPanelSlot;
class UCanvasPanel;
class UFont;
class UImage;
class UTexture2D;
class UTextureRenderTarget2D;
class SMountainMinimap;

USTRUCT()
struct FTGExplorationMapMarker
{
    GENERATED_BODY()

    UPROPERTY(Transient) TObjectPtr<UImage> Image;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanelSlot> Slot;
    TWeakObjectPtr<AActor> Landmark;
    FName GuardianId;
    bool bCrystal = false;
    bool bCleared = false;
};

UCLASS()
class THEGAME_API UTGExplorationMapWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UTGExplorationMapWidget(const FObjectInitializer& Initializer);
    static void AttachMinimap(UUserWidget& HUD, UButton& MapButton);
    bool InitializeMap();

    UFUNCTION(BlueprintPure, Category="Exploration|Map")
    UTexture2D* GetDisplayedPassTexture() const { return DisplayedPassTexture; }

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;
    virtual void NativeDestruct() override;

private:
    void InitializeMinimap();
    bool CaptureTerrain(UWorld& World, APawn& Hero, FBox Bounds);
    FVector2D ProjectToMap(const FVector& WorldLocation) const;
    void AddMarkers(UCanvasPanel& Canvas);
    void RefreshMapState();
    void UpdateFullMapLayout(const FGeometry& ViewportGeometry);
    void UpdateMapView(FVector2D ViewSize);

    UPROPERTY() TObjectPtr<UTexture2D> PassGlowing;
    UPROPERTY() TObjectPtr<UTexture2D> PassDark;
    UPROPERTY() TObjectPtr<UTexture2D> FrameTexture;
    UPROPERTY() TObjectPtr<UTexture2D> CloseTexture;
    UPROPERTY() TObjectPtr<UTexture2D> CampTexture;
    UPROPERTY() TObjectPtr<UTexture2D> HeroTexture;
    UPROPERTY() TObjectPtr<UTexture2D> CrystalIntact;
    UPROPERTY() TObjectPtr<UTexture2D> CrystalBroken;
    UPROPERTY() TObjectPtr<UTexture2D> MiniCampTexture;
    UPROPERTY() TObjectPtr<UTexture2D> MiniHeroTexture;
    UPROPERTY() TObjectPtr<UTexture2D> MiniCrystalIntact;
    UPROPERTY() TObjectPtr<UTexture2D> MiniCrystalBroken;
    UPROPERTY() TObjectPtr<UFont> TitleFont;

    UPROPERTY(Transient) TObjectPtr<ASceneCapture2D> MapCapture;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> MapTexture;
    UPROPERTY(Transient) TObjectPtr<UImage> MapImage;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> DisplayedPassTexture;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanelSlot> HeroMarker;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanelSlot> FullMapScaleSlot;
    UPROPERTY(Transient) TArray<FTGExplorationMapMarker> Markers;
    TArray<TWeakObjectPtr<UWidget>> HudRailWidgets;
    TSharedPtr<SMountainMinimap> MinimapArtwork;
    FVector MapCenter = FVector::ZeroVector;
    double MapWidth = 1.0;
    bool bMountainPass = false;
};
