#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGExplorationMapWidget.generated.h"

class ASceneCapture2D;
class UButton;
class UCanvasPanelSlot;
class UTextureRenderTarget2D;

UCLASS()
class THEGAME_API UTGExplorationMapWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    static void AttachMinimap(UUserWidget& HUD, UButton& MapButton);
    bool InitializeMap();

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;
    virtual void NativeDestruct() override;

private:
    bool CaptureTerrain(UWorld& World, APawn& Hero, FBox Bounds);
    FVector2D ProjectToMap(const FVector& WorldLocation) const;
    void UpdateHeroPosition();

    UPROPERTY(Transient) TObjectPtr<ASceneCapture2D> MapCapture;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> MapTexture;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanelSlot> HeroMarker;
    FVector MapCenter = FVector::ZeroVector;
    double MapWidth = 1.0;
};
