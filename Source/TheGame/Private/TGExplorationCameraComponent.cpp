#include "TGExplorationCameraComponent.h"

#include "TGClickNavigationComponent.h"
#include "JRPGPrototype.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"

UTGExplorationCameraComponent::UTGExplorationCameraComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UTGExplorationCameraComponent::BeginPlay()
{
    Super::BeginPlay();
    // Read this frame's input before updating the spring arm later in the frame.
    AddTickPrerequisiteActor(GetOwner());
}

APlayerController* UTGExplorationCameraComponent::GetPlayerController() const
{
    return Cast<APlayerController>(GetOwner());
}

void UTGExplorationCameraComponent::PrepareViewToggle()
{
    APlayerController* PC = GetPlayerController();
    USpringArmComponent* Boom = FindCameraBoom();
    if (!PC || !Boom) return;
    if (!bTopDownCameraEnabled)
    {
        CachedThirdPersonRotation = PC->GetControlRotation();
        CachedThirdPersonArmLength = Boom->TargetArmLength;
    }
    else CachedTopDownRotation = PC->GetControlRotation();
    StopOrbit(false);
}

FTGExplorationViewState UTGExplorationCameraComponent::CaptureViewState()
{
    FTGExplorationViewState State;
    APlayerController* PC = GetPlayerController();
    USpringArmComponent* Boom = FindCameraBoom();
    if (!PC || !Boom) return State;
    State.bValid = true;
    State.bTopDown = bTopDownCameraEnabled;
    State.ThirdPersonRotation = bTopDownCameraEnabled ? CachedThirdPersonRotation : PC->GetControlRotation();
    State.ThirdPersonArmLength = bTopDownCameraEnabled ? CachedThirdPersonArmLength : Boom->TargetArmLength;
    State.bHasTopDownView = bHasTopDownState;
    State.TopDownRotation = bTopDownCameraEnabled ? PC->GetControlRotation() : CachedTopDownRotation;
    // Save the requested distance, not a temporary interpolation/collision correction.
    State.TopDownArmLength = DesiredArmLength;
    return State;
}

void UTGExplorationCameraComponent::RestoreViewState(const FTGExplorationViewState& State)
{
    APlayerController* PC = GetPlayerController();
    USpringArmComponent* Boom = FindCameraBoom();
    if (!State.bValid || !PC || !Boom) return;
    StopOrbit(false);
    CachedThirdPersonRotation = State.ThirdPersonRotation;
    CachedThirdPersonArmLength = State.ThirdPersonArmLength;
    CachedTopDownRotation = State.TopDownRotation;
    DesiredArmLength = FMath::Clamp(State.TopDownArmLength, MinArmLength, FMath::Max(MinArmLength, MaxArmLength));
    bHasTopDownState = State.bHasTopDownView;
    bTopDownCameraEnabled = State.bTopDown;
    Boom->TargetArmLength = State.bTopDown ? DesiredArmLength : CachedThirdPersonArmLength;
    PC->SetControlRotation(State.bTopDown ? CachedTopDownRotation : CachedThirdPersonRotation);
    // ExplorationReady resets locks on the new controller immediately before restoration.
    if (State.bTopDown) PC->SetIgnoreLookInput(true);
    OnViewStateRestored.Broadcast(State);
}

USpringArmComponent* UTGExplorationCameraComponent::FindCameraBoom()
{
    const APlayerController* PC = GetPlayerController();
    USpringArmComponent* Found = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<USpringArmComponent>() : nullptr;
    if (CameraBoom != Found)
    {
        if (IsValid(CameraBoom)) CameraBoom->RemoveTickPrerequisiteComponent(this);
        CameraBoom = Found;
        if (CameraBoom) CameraBoom->AddTickPrerequisiteComponent(this);
    }
    return CameraBoom;
}

bool UTGExplorationCameraComponent::IsWorldUIBlocked() const
{
    const APlayerController* PC = GetPlayerController();
    const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
    const UTGClickNavigationComponent* Navigation = PC ? PC->FindComponentByClass<UTGClickNavigationComponent>() : nullptr;
    const UJRPGPrototypeGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance<UJRPGPrototypeGameInstance>() : nullptr;
    return !PC || (Navigation && Navigation->bUIBlocked) || (GI && GI->IsInBattle())
        || (LP && LP->ViewportClient && LP->ViewportClient->IgnoreInput());
}

bool UTGExplorationCameraComponent::CanControlCamera(bool bRequireScenePointer) const
{
    APlayerController* PC = GetPlayerController();
    return bTopDownCameraEnabled && PC && PC->IsLocalController() && !IsWorldUIBlocked()
        && (!bRequireScenePointer || UTGClickNavigationComponent::IsPointerOverScene(PC));
}

void UTGExplorationCameraComponent::SetTopDownCameraEnabled(bool bEnabled)
{
    if (bTopDownCameraEnabled == bEnabled) return;
    bTopDownCameraEnabled = bEnabled;
    if (!bEnabled)
    {
        // The Blueprint already restored third-person cursor, angle and distance.
        StopOrbit(false);
        return;
    }
    USpringArmComponent* Boom = FindCameraBoom();
    APlayerController* PC = GetPlayerController();
    if (!Boom || !PC) return;
    if (!bHasTopDownState)
    {
        DesiredArmLength = FMath::Clamp(Boom->TargetArmLength, MinArmLength, MaxArmLength);
        CachedTopDownRotation = PC->GetControlRotation();
        bHasTopDownState = true;
    }
    else
    {
        Boom->TargetArmLength = DesiredArmLength;
        PC->SetControlRotation(CachedTopDownRotation);
    }
}

void UTGExplorationCameraComponent::ZoomCamera(float WheelSteps)
{
    if (!FMath::IsFinite(WheelSteps) || !CanControlCamera(!bOrbiting)) return;
    DesiredArmLength = FMath::Clamp(DesiredArmLength - WheelSteps * ZoomStep,
        MinArmLength, FMath::Max(MinArmLength, MaxArmLength));
}

bool UTGExplorationCameraComponent::BeginOrbit()
{
    if (bOrbiting) return true;
    if (!CanControlCamera(true) || !FindCameraBoom()) return false;
    APlayerController* PC = GetPlayerController();
    if (!PC->GetMousePosition(CursorBeforeOrbit.X, CursorBeforeOrbit.Y)) return false;
    bOrbiting = true;
    PC->bShowMouseCursor = false;
    // Capture raw motion, so rotation is not limited by the screen edges.
    FInputModeGameOnly Mode;
    Mode.SetConsumeCaptureMouseDown(false);
    PC->SetInputMode(Mode);
    return true;
}

void UTGExplorationCameraComponent::StopOrbit(bool bRestoreInput)
{
    if (!bOrbiting) return;
    bOrbiting = false;
    APlayerController* PC = GetPlayerController();
    if (!PC || !bTopDownCameraEnabled) return;
    PC->bShowMouseCursor = true;
    if (bRestoreInput && !IsWorldUIBlocked())
    {
        FInputModeGameAndUI Mode;
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        Mode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Mode);
        PC->SetMouseLocation(FMath::RoundToInt(CursorBeforeOrbit.X), FMath::RoundToInt(CursorBeforeOrbit.Y));
    }
}

void UTGExplorationCameraComponent::EndOrbit()
{
    StopOrbit(true);
}

void UTGExplorationCameraComponent::RotateCamera(FVector2D MouseDelta)
{
    if (!bOrbiting || MouseDelta.ContainsNaN() || !CanControlCamera(false)) return;
    APlayerController* PC = GetPlayerController();
    FRotator Rotation = PC->GetControlRotation();
    Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw + MouseDelta.X * OrbitSensitivity);
    Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + MouseDelta.Y * OrbitSensitivity,
        MinPitch, FMath::Max(MinPitch, MaxPitch));
    Rotation.Roll = 0;
    PC->SetControlRotation(Rotation);
    CachedTopDownRotation = Rotation;
}

void UTGExplorationCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!bTopDownCameraEnabled) return;
    if (IsWorldUIBlocked())
    {
        // Do not replace a modal UIOnly mode with GameAndUI while aborting a drag.
        StopOrbit(false);
        return;
    }
    APlayerController* PC = GetPlayerController();
    if (USpringArmComponent* Boom = FindCameraBoom())
        Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, DesiredArmLength, DeltaTime, ZoomInterpSpeed);
    if (bOrbiting && PC)
    {
        const ULocalPlayer* LP = PC->GetLocalPlayer();
        const FViewport* Viewport = LP && LP->ViewportClient ? LP->ViewportClient->Viewport : nullptr;
        if (!PC->IsInputKeyDown(EKeys::RightMouseButton) || (Viewport && !Viewport->HasFocus()))
            StopOrbit(true);
        else
        {
            FVector2D Delta;
            PC->GetInputMouseDelta(Delta.X, Delta.Y);
            RotateCamera(Delta);
        }
    }
    if (PC) CachedTopDownRotation = PC->GetControlRotation();
}

void UTGExplorationCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopOrbit(false);
    if (IsValid(CameraBoom)) CameraBoom->RemoveTickPrerequisiteComponent(this);
    Super::EndPlay(EndPlayReason);
}
