#include "TGBattleCameraComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "TGHexGridManager.h"
#include "TGPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogTGBattleCamera, Log, All);

namespace
{
    constexpr double BoardPadding = 400.0;
    constexpr double DragThresholdPixels = 6.0;
    constexpr float PanSpeed = 1100.0f;
    constexpr float KeyboardTurnSpeed = 90.0f;
    constexpr double MouseDegreesPerPixel = 0.24;
    constexpr float ViewInterpolationSpeed = 10.0f;
    constexpr double LowestPitch = -75.0;
    constexpr double HighestPitch = -25.0;
}

ATGBattleCameraView::ATGBattleCameraView()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool UTGBattleCameraComponent::CanControl(const ATGPlayerController& Controller) const
{
    return Controller.IsLocalController() && Controller.IsActorTickEnabled() && !Controller.IsPaused()
        && !Controller.IsMoveInputIgnored() && Controller.CurrentActionState != EPlayerActionState::InUI
        && (!CameraView || Controller.GetViewTarget() == CameraView);
}

bool UTGBattleCameraComponent::HandleInput(ATGPlayerController& Controller, const FInputKeyEventArgs& Input)
{
    const FKey& Key = Input.Key;
    const bool bCanControl = CanControl(Controller);
    if (Key == EKeys::RightMouseButton)
    {
        if (Input.Event == IE_Released)
        {
            bRightMouseReleased = bRightMouseDown;
        }
        else if ((Input.Event == IE_Pressed || Input.Event == IE_DoubleClick) && bCanControl && !bRightMouseDown)
        {
            bRightMouseDown = true;
            if (UGameViewportClient* Viewport = Controller.GetWorld()->GetGameViewport())
            {
                // Slate reads this after InputKey, when acquiring high-precision capture for the press.
                bPreviousHideCursorDuringCapture = Viewport->HideCursorDuringCapture();
                Viewport->SetHideCursorDuringCapture(true);
                bRestoreCaptureSetting = true;
            }
        }
        return true;
    }

    if (bRightMouseDown && (Key == EKeys::MouseX || Key == EKeys::MouseY))
    {
        if (bCanControl && Input.Event != IE_Released && FMath::IsFinite(Input.AmountDepressed))
        {
            (Key == EKeys::MouseX ? MouseDelta.X : MouseDelta.Y) += Input.AmountDepressed;
        }
        return true;
    }

    if (Key == EKeys::MouseWheelAxis)
    {
        if (bCanControl && Input.Event != IE_Released && FMath::IsFinite(Input.AmountDepressed)) WheelSteps += Input.AmountDepressed;
        return true;
    }
    // Slate also emits a digital scroll key for each wheel event. The analog event supplies the steps.
    if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown) return true;

    if (Key == EKeys::Home)
    {
        if (bCanControl && Input.Event == IE_Pressed) bResetRequested = true;
        return true;
    }

    if (Key == EKeys::W || Key == EKeys::A || Key == EKeys::S || Key == EKeys::D
        || Key == EKeys::Up || Key == EKeys::Left || Key == EKeys::Down || Key == EKeys::Right
        || Key == EKeys::Q || Key == EKeys::E)
    {
        UE_LOG(LogTGBattleCamera, VeryVerbose, TEXT("Key %s event %d enabled %d view %s rig %s"),
            *Key.ToString(), int32(Input.Event), bCanControl, *GetNameSafe(Controller.GetViewTarget()), *GetNameSafe(CameraView));
        if (Input.Event == IE_Released) HeldKeys.Remove(Key);
        else if (bCanControl && Input.Event == IE_Pressed) HeldKeys.Add(Key);
        return true;
    }
    return false;
}

bool UTGBattleCameraComponent::BeginView(ATGPlayerController& Controller, const ATGHexGridManager& Grid)
{
    if (!Controller.PlayerCameraManager || !Controller.GetViewTarget() || Grid.HexGridData.IsEmpty()) return false;

    FBox Board(ForceInit);
    for (const FHexTileData& Tile : Grid.HexGridData) Board += Tile.WorldLocation;
    BoardCenter = Board.GetCenter();
    FocusBounds = Board.ExpandBy(FVector(BoardPadding, BoardPadding, 0.0));

    const FMinimalViewInfo SourceView = Controller.PlayerCameraManager->GetCameraCacheView();
    StartRotation = SourceView.Rotation.GetNormalized();
    const FVector Direction = StartRotation.Vector();
    const double PlaneDistance = Direction.Z < -UE_SMALL_NUMBER ? (BoardCenter.Z - SourceView.Location.Z) / Direction.Z : 0.0;
    const double CenterDistance = FVector::DotProduct(BoardCenter - SourceView.Location, Direction);
    StartDistance = static_cast<float>(PlaneDistance > 0.0 && Direction.Z < -0.1
        ? PlaneDistance : FMath::Max(CenterDistance, static_cast<double>(MinZoom)));
    MinZoom = FMath::Min(MinZoom, StartDistance);
    MaxZoom = FMath::Max3(MaxZoom, StartDistance, static_cast<float>(Board.GetExtent().Size2D() * 1.6));
    StartOrthoWidth = SourceView.OrthoWidth;
    Focus = SourceView.Location + Direction * StartDistance;
    TargetFocus = ClampFocus(Focus);
    OrbitRotation = TargetRotation = StartRotation;
    ZoomDistance = TargetDistance = StartDistance;

    FActorSpawnParameters Spawn;
    Spawn.Owner = &Controller;
    Spawn.ObjectFlags = RF_Transient;
    CameraView = GetWorld()->SpawnActor<ATGBattleCameraView>(SourceView.Location, SourceView.Rotation, Spawn);
    if (!CameraView) return false;
    CameraView->View = SourceView;
    Controller.SetViewTarget(CameraView);
    UE_LOG(LogTGBattleCamera, Verbose, TEXT("Initialized at %s with focus %s and zoom range %.0f to %.0f"),
        *SourceView.Location.ToCompactString(), *Focus.ToCompactString(), MinZoom, MaxZoom);
    return true;
}

void UTGBattleCameraComponent::UpdateView(ATGPlayerController& Controller, const ATGHexGridManager* Grid, float DeltaTime)
{
    if (!CanControl(Controller))
    {
        ClearInput(Controller);
        return;
    }

    FVector2D OrbitDelta = FVector2D::ZeroVector;
    if (bRightMouseDown)
    {
        if (bDragging || MouseDelta.SizeSquared() >= FMath::Square(DragThresholdPixels))
        {
            bDragging = true;
            OrbitDelta = MouseDelta;
            MouseDelta = FVector2D::ZeroVector;
        }
        if (bRightMouseReleased)
        {
            if (!bDragging) Controller.CancelAction();
            EndRightMouseGesture(Controller);
        }
    }

    const FVector2D Pan(
        int32(HeldKeys.Contains(EKeys::W) || HeldKeys.Contains(EKeys::Up)) - int32(HeldKeys.Contains(EKeys::S) || HeldKeys.Contains(EKeys::Down)),
        int32(HeldKeys.Contains(EKeys::D) || HeldKeys.Contains(EKeys::Right)) - int32(HeldKeys.Contains(EKeys::A) || HeldKeys.Contains(EKeys::Left)));
    const int32 Turn = int32(HeldKeys.Contains(EKeys::E)) - int32(HeldKeys.Contains(EKeys::Q));
    if (!CameraView)
    {
        if (!IsValid(Grid) || (Pan.IsZero() && Turn == 0 && OrbitDelta.IsZero() && WheelSteps == 0.0f && !bResetRequested)) return;
        if (!BeginView(Controller, *Grid)) return;
    }

    if (bResetRequested)
    {
        TargetFocus = BoardCenter;
        TargetRotation = StartRotation;
        TargetDistance = StartDistance;
    }
    else
    {
        const FRotationMatrix YawBasis(FRotator(0.0, OrbitRotation.Yaw, 0.0));
        const FVector2D Direction = Pan.GetClampedToMaxSize(1.0);
        TargetFocus = ClampFocus(TargetFocus + YawBasis.TransformVector(FVector(Direction.X, Direction.Y, 0.0)) * (PanSpeed * DeltaTime));
        TargetRotation.Yaw = FRotator::NormalizeAxis(TargetRotation.Yaw + Turn * KeyboardTurnSpeed * DeltaTime + OrbitDelta.X * MouseDegreesPerPixel);
        if (!OrbitDelta.IsZero())
        {
            TargetRotation.Pitch = FMath::Clamp(TargetRotation.Pitch + OrbitDelta.Y * MouseDegreesPerPixel, LowestPitch, HighestPitch);
        }
        if (WheelSteps != 0.0f)
        {
            const float Scale = FMath::Pow(0.86f, FMath::Clamp(WheelSteps, -24.0f, 24.0f));
            TargetDistance = FMath::Clamp(TargetDistance * Scale, MinZoom, MaxZoom);
        }
    }
    bResetRequested = false;
    WheelSteps = 0.0f;

    Focus = FMath::VInterpTo(Focus, TargetFocus, DeltaTime, ViewInterpolationSpeed);
    OrbitRotation = FMath::RInterpTo(OrbitRotation, TargetRotation, DeltaTime, ViewInterpolationSpeed);
    ZoomDistance = FMath::FInterpTo(ZoomDistance, TargetDistance, DeltaTime, ViewInterpolationSpeed);
    auto& View = CameraView->View;
    View.Location = Focus - OrbitRotation.Vector() * ZoomDistance;
    View.Rotation = OrbitRotation;
    if (View.ProjectionMode == ECameraProjectionMode::Orthographic) View.OrthoWidth = StartOrthoWidth * (ZoomDistance / StartDistance);
    CameraView->SetActorLocationAndRotation(View.Location, View.Rotation);
}

FVector UTGBattleCameraComponent::ClampFocus(const FVector& Point) const
{
    return FVector(FMath::Clamp(Point.X, FocusBounds.Min.X, FocusBounds.Max.X),
        FMath::Clamp(Point.Y, FocusBounds.Min.Y, FocusBounds.Max.Y), Point.Z);
}

void UTGBattleCameraComponent::EndRightMouseGesture(ATGPlayerController& Controller)
{
    if (bRestoreCaptureSetting)
    {
        if (UGameViewportClient* Viewport = Controller.GetWorld()->GetGameViewport())
        {
            Viewport->SetHideCursorDuringCapture(bPreviousHideCursorDuringCapture);
        }
        bRestoreCaptureSetting = false;
    }
    bRightMouseDown = bRightMouseReleased = bDragging = false;
    MouseDelta = FVector2D::ZeroVector;
}

void UTGBattleCameraComponent::ClearInput(ATGPlayerController& Controller)
{
    EndRightMouseGesture(Controller);
    HeldKeys.Reset();
    WheelSteps = 0.0f;
    bResetRequested = false;
    TargetFocus = Focus;
    TargetRotation = OrbitRotation;
    TargetDistance = ZoomDistance;
}

void UTGBattleCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* Controller = Cast<ATGPlayerController>(GetOwner())) EndRightMouseGesture(*Controller);
    if (IsValid(CameraView)) CameraView->Destroy();
    Super::EndPlay(EndPlayReason);
}
