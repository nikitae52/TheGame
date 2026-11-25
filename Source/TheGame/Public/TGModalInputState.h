#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"

class APlayerController;
class UUserWidget;
class SWidget;

/** One modal input lease. Restores only the locks and navigation policy it changed. */
struct THEGAME_API FTGModalInputState
{
    void CaptureAndLock(APlayerController* PC, UUserWidget* FocusWidget, bool bGameAndUI = false);
    void Restore();
    UWorld* GetWorld() const { return World.Get(); }

private:
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<UWorld> World;
    TWeakPtr<SWidget> Focus;
    FString Mode;
    bool bLocked=false,bCursor=false,bClick=false,bHover=false,bIgnore=false,bHideCursor=false,bNavigationBlocked=false;
    int32 ActionState=0;
    EMouseCaptureMode Capture=EMouseCaptureMode::NoCapture;
    EMouseLockMode Lock=EMouseLockMode::DoNotLock;
};
