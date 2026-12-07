#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraTypes.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "TGBattleCameraComponent.generated.h"

class ATGHexGridManager;
class ATGPlayerController;
struct FInputKeyEventArgs;

UCLASS(NotPlaceable, Transient)
class ATGBattleCameraView : public AActor
{
    GENERATED_BODY()

public:
    ATGBattleCameraView();

    UPROPERTY(Transient)
    FMinimalViewInfo View;
    void CalcCamera(float DeltaTime, FMinimalViewInfo& OutView) override { OutView = View; }
};

UCLASS()
class THEGAME_API UTGBattleCameraComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    bool HandleInput(ATGPlayerController& Controller, const FInputKeyEventArgs& Input);
    void UpdateView(ATGPlayerController& Controller, const ATGHexGridManager* Grid, float DeltaTime);
    void ClearInput(ATGPlayerController& Controller);
    bool IsDragging() const { return bDragging; }

private:
    bool BeginView(ATGPlayerController& Controller, const ATGHexGridManager& Grid);
    bool CanControl(const ATGPlayerController& Controller) const;
    FVector ClampFocus(const FVector& Point) const;
    void EndRightMouseGesture(ATGPlayerController& Controller);
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(Transient)
    TObjectPtr<ATGBattleCameraView> CameraView;

    UPROPERTY(VisibleInstanceOnly, Category = "Battle Camera")
    FVector Focus = FVector::ZeroVector;

    UPROPERTY(VisibleInstanceOnly, Category = "Battle Camera")
    FRotator OrbitRotation = FRotator::ZeroRotator;

    UPROPERTY(VisibleInstanceOnly, Category = "Battle Camera")
    float ZoomDistance = 0.0f;

    UPROPERTY(VisibleInstanceOnly, Category = "Battle Camera")
    float MinZoom = 600.0f;

    UPROPERTY(VisibleInstanceOnly, Category = "Battle Camera")
    float MaxZoom = 2600.0f;

    FBox FocusBounds = FBox(ForceInit);
    FVector BoardCenter = FVector::ZeroVector;
    FVector TargetFocus = FVector::ZeroVector;
    FRotator StartRotation = FRotator::ZeroRotator;
    FRotator TargetRotation = FRotator::ZeroRotator;
    float StartDistance = 0.0f;
    float StartOrthoWidth = 0.0f;
    float TargetDistance = 0.0f;

    TSet<FKey> HeldKeys;
    FVector2D MouseDelta = FVector2D::ZeroVector;
    float WheelSteps = 0.0f;
    bool bResetRequested = false;
    bool bRightMouseDown = false;
    bool bRightMouseReleased = false;
    bool bDragging = false;
    bool bRestoreCaptureSetting = false;
    bool bPreviousHideCursorDuringCapture = false;
};
