#include "TGModalInputState.h"
#include "TGClickNavigationComponent.h"
#include "TGExplorationCameraComponent.h"
#include "TGPlayerController.h"
#include "TGExplorationHUDSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void FTGModalInputState::CaptureAndLock(APlayerController* PC,UUserWidget* Widget,bool bGameAndUI)
{
    Restore();
    auto* LP=PC?PC->GetLocalPlayer():nullptr;
    auto* Viewport=LP?LP->ViewportClient.Get():nullptr;
    if(!PC||!Viewport||!Widget)return;
    // Finish a captured RMB drag before saving the input policy to restore after closing.
    if(auto* Camera=PC->FindComponentByClass<UTGExplorationCameraComponent>())
    {Camera->CloseContextMenuForExternalUI(Widget);Camera->EndOrbit();}
    if(auto* Tactical=Cast<ATGPlayerController>(PC))Tactical->CancelBattleCameraInput();
    Controller=PC;World=PC->GetWorld();
    Focus=FSlateApplication::Get().GetUserFocusedWidget(LP->GetControllerId());
    bCursor=PC->bShowMouseCursor;bClick=PC->bEnableClickEvents;bHover=PC->bEnableMouseOverEvents;
    bIgnore=Viewport->IgnoreInput();Capture=Viewport->GetMouseCaptureMode();Lock=Viewport->GetMouseLockMode();
    bHideCursor=Viewport->HideCursorDuringCapture();
#if UE_ENABLE_DEBUG_DRAWING
    Mode=PC->GetCurrentInputModeDebugString();
#else
    Mode=bIgnore?TEXT("UIOnly"):(Capture==EMouseCaptureMode::CapturePermanently||Capture==EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown)?TEXT("GameOnly"):TEXT("GameAndUI");
#endif
    if(auto* Nav=PC->FindComponentByClass<UTGClickNavigationComponent>())
    {bNavigationBlocked=Nav->bUIBlocked;Nav->SetUIBlocked(true);}
    if(auto* Tactical=Cast<ATGPlayerController>(PC))
    {ActionState=int32(Tactical->CurrentActionState);Tactical->CurrentActionState=EPlayerActionState::InUI;}
    PC->SetIgnoreMoveInput(true);PC->SetIgnoreLookInput(true);bLocked=true;
    PC->FlushPressedKeys();
    if(APawn* Pawn=PC->GetPawn())Pawn->ConsumeMovementInputVector();
    if(auto* Character=Cast<ACharacter>(PC->GetPawn()))Character->GetCharacterMovement()->StopMovementImmediately();
    PC->bShowMouseCursor=true;PC->bEnableClickEvents=false;PC->bEnableMouseOverEvents=false;
    if(bGameAndUI)
    {
        FInputModeGameAndUI Input;Input.SetWidgetToFocus(Widget->TakeWidget());
        Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);Input.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Input);
    }
    else
    {
        FInputModeUIOnly Input;Input.SetWidgetToFocus(Widget->TakeWidget());Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Input);
    }
    Widget->SetUserFocus(PC);
}

void FTGModalInputState::Restore()
{
    auto* PC=Controller.Get();auto* LP=PC?PC->GetLocalPlayer():nullptr;
    auto* Viewport=LP?LP->ViewportClient.Get():nullptr;
    if(bLocked&&PC&&PC->GetWorld()==World.Get()&&Viewport)
    {
        PC->SetIgnoreMoveInput(false);PC->SetIgnoreLookInput(false);PC->FlushPressedKeys();
        if(auto* Nav=PC->FindComponentByClass<UTGClickNavigationComponent>())Nav->SetUIBlocked(bNavigationBlocked);
        if(auto* Tactical=Cast<ATGPlayerController>(PC))Tactical->CurrentActionState=EPlayerActionState(ActionState);
        const auto SavedFocus=Focus.Pin();
        if(Mode.Contains(TEXT("UIOnly"))||bIgnore)
        {FInputModeUIOnly Input;Input.SetLockMouseToViewportBehavior(Lock);if(SavedFocus)Input.SetWidgetToFocus(SavedFocus);PC->SetInputMode(Input);}
        else if(Mode.Contains(TEXT("GameAndUI"))||Mode.Contains(TEXT("Game and UI")))
        {FInputModeGameAndUI Input;Input.SetLockMouseToViewportBehavior(Lock);Input.SetHideCursorDuringCapture(bHideCursor);if(SavedFocus)Input.SetWidgetToFocus(SavedFocus);PC->SetInputMode(Input);}
        else PC->SetInputMode(FInputModeGameOnly());
        Viewport->SetIgnoreInput(bIgnore);Viewport->SetMouseCaptureMode(Capture);Viewport->SetMouseLockMode(Lock);Viewport->SetHideCursorDuringCapture(bHideCursor);
        PC->bShowMouseCursor=bCursor;PC->bEnableClickEvents=bClick;PC->bEnableMouseOverEvents=bHover;
        if(SavedFocus)FSlateApplication::Get().SetUserFocus(LP->GetControllerId(),SavedFocus,EFocusCause::SetDirectly);
        // Alt may have been released while UIOnly consumed the key-up. Use its current state.
        if(auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC))HUD->SynchronizePointerMode();
    }
    bLocked=false;Controller.Reset();World.Reset();Focus.Reset();
}
