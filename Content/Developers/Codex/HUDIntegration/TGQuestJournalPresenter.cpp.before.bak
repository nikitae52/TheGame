#include "QuestJournal/TGQuestJournalPresenter.h"

#include "TGPlayerController.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "UObject/ConstructorHelpers.h"

UTGQuestJournalPresenter::UTGQuestJournalPresenter()
{
    static ConstructorHelpers::FClassFinder<UTGQuestJournalWidget> Widget(TEXT("/Game/UI/QuestJournal/WBP_QuestJournal"));
    JournalClass=Widget.Class;
}

void UTGQuestJournalLibrary::BindOpenWorldJournalButton(UUserWidget* OpenWorldUI)
{
    if(!OpenWorldUI||!OpenWorldUI->WidgetTree)return;
    if(auto* Owner=GetPresenter(OpenWorldUI->GetOwningPlayer()))
        Owner->BindLauncher(Cast<UButton>(OpenWorldUI->WidgetTree->FindWidget(TEXT("Btn_Quests"))));
}
void UTGQuestJournalPresenter::BindLauncher(UButton* Button)
{
    if(Button)Button->OnClicked.AddUniqueDynamic(this,&ThisClass::HandleOpenRequested);
}
void UTGQuestJournalPresenter::HandleOpenRequested(){OpenJournal();}

UTGQuestJournalPresenter* UTGQuestJournalLibrary::GetPresenter(APlayerController* PC)
{
    return PC&&PC->GetLocalPlayer()?PC->GetLocalPlayer()->GetSubsystem<UTGQuestJournalPresenter>():nullptr;
}
UTGQuestJournalWidget* UTGQuestJournalLibrary::OpenJournal(APlayerController* PC)
{
    auto* Owner=GetPresenter(PC);return Owner?Owner->OpenJournal():nullptr;
}
void UTGQuestJournalLibrary::CloseJournal(APlayerController* PC){if(auto* Owner=GetPresenter(PC))Owner->CloseJournal();}
bool UTGQuestJournalLibrary::IsJournalOpen(APlayerController* PC){auto* Owner=GetPresenter(PC);return Owner&&Owner->IsJournalOpen();}

UTGQuestJournalWidget* UTGQuestJournalPresenter::OpenJournal()
{
    if(Journal)return Journal;
    if(bClosing)RestoreInput();
    auto* PC=GetLocalPlayer()->GetPlayerController(GetWorld());
    auto* Viewport=GetLocalPlayer()->ViewportClient.Get();
    if(!PC||!Viewport||!PC->IsLocalController())return nullptr;
    auto* Class=JournalClass.Get();
    if(!Class)return nullptr;
    auto* NewJournal=CreateWidget<UTGQuestJournalWidget>(PC,Class);
    if(!NewJournal)return nullptr;
    SavedController=PC;SavedWorld=PC->GetWorld();
    SavedFocus=FSlateApplication::Get().GetUserFocusedWidget(GetLocalPlayer()->GetControllerId());
    bSavedCursor=PC->bShowMouseCursor;bSavedClick=PC->bEnableClickEvents;bSavedHover=PC->bEnableMouseOverEvents;
    bSavedIgnore=Viewport->IgnoreInput();SavedCapture=Viewport->GetMouseCaptureMode();SavedLock=Viewport->GetMouseLockMode();
    bSavedHideCursor=Viewport->HideCursorDuringCapture();
#if UE_ENABLE_DEBUG_DRAWING
    SavedMode=PC->GetCurrentInputModeDebugString();
#else
    SavedMode=bSavedIgnore?TEXT("UIOnly"):(SavedCapture==EMouseCaptureMode::CapturePermanently||SavedCapture==EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown)?TEXT("GameOnly"):TEXT("GameAndUI");
#endif
    if(auto* Tactical=Cast<ATGPlayerController>(PC))
    {SavedActionState=int32(Tactical->CurrentActionState);Tactical->CurrentActionState=EPlayerActionState::InUI;}
    PC->SetIgnoreMoveInput(true);PC->SetIgnoreLookInput(true);bInputLocked=true;
    PC->FlushPressedKeys();
    if(APawn* Pawn=PC->GetPawn())Pawn->ConsumeMovementInputVector();
    if(auto* Character=Cast<ACharacter>(PC->GetPawn())){Character->StopJumping();Character->GetCharacterMovement()->StopMovementImmediately();}
    Journal=NewJournal;
    Journal->OnCloseRequested.AddUniqueDynamic(this,&ThisClass::HandleCloseRequested);
    Journal->AddToPlayerScreen(9000);
    PC->bShowMouseCursor=true;PC->bEnableClickEvents=false;PC->bEnableMouseOverEvents=false;
    FInputModeUIOnly Mode;Mode.SetWidgetToFocus(Journal->TakeWidget());Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);Journal->SetUserFocus(PC);
    OnJournalOpened.Broadcast(Journal);
    return Journal;
}

void UTGQuestJournalPresenter::HandleCloseRequested(){CloseJournal();}
void UTGQuestJournalPresenter::CloseJournal()
{
    if(!Journal||bClosing)return;
    bClosing=true;
    auto* ClosingJournal=Journal.Get();Journal=nullptr;
    ClosingJournal->OnCloseRequested.RemoveDynamic(this,&ThisClass::HandleCloseRequested);
    ClosingJournal->RemoveFromParent();
    // Keep UIOnly until the closing mouse-up has completed its route. No click-through.
    if(auto* World=SavedWorld.Get())RestoreTimer=World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this,&ThisClass::RestoreInput));
    else RestoreInput();
}
void UTGQuestJournalPresenter::RestoreInput()
{
    if(auto* World=SavedWorld.Get())World->GetTimerManager().ClearTimer(RestoreTimer);
    auto* PC=SavedController.Get();auto* Viewport=GetLocalPlayer()->ViewportClient.Get();
    if(PC&&PC->GetWorld()==SavedWorld.Get()&&Viewport)
    {
        if(bInputLocked){PC->SetIgnoreMoveInput(false);PC->SetIgnoreLookInput(false);}
        PC->FlushPressedKeys();
        if(auto* Tactical=Cast<ATGPlayerController>(PC))Tactical->CurrentActionState=EPlayerActionState(SavedActionState);
        const auto Focus=SavedFocus.Pin();
        if(SavedMode.Contains(TEXT("UIOnly"))||bSavedIgnore)
        {FInputModeUIOnly Mode;Mode.SetLockMouseToViewportBehavior(SavedLock);if(Focus)Mode.SetWidgetToFocus(Focus);PC->SetInputMode(Mode);}
        else if(SavedMode.Contains(TEXT("GameAndUI"))||SavedMode.Contains(TEXT("Game and UI")))
        {FInputModeGameAndUI Mode;Mode.SetLockMouseToViewportBehavior(SavedLock);Mode.SetHideCursorDuringCapture(bSavedHideCursor);if(Focus)Mode.SetWidgetToFocus(Focus);PC->SetInputMode(Mode);}
        else PC->SetInputMode(FInputModeGameOnly());
        // Preserve the actual viewport policy as well as the standard input-mode choice.
        Viewport->SetIgnoreInput(bSavedIgnore);Viewport->SetMouseCaptureMode(SavedCapture);Viewport->SetMouseLockMode(SavedLock);Viewport->SetHideCursorDuringCapture(bSavedHideCursor);
        PC->bShowMouseCursor=bSavedCursor;PC->bEnableClickEvents=bSavedClick;PC->bEnableMouseOverEvents=bSavedHover;
        if(Focus)FSlateApplication::Get().SetUserFocus(GetLocalPlayer()->GetControllerId(),Focus,EFocusCause::SetDirectly);
    }
    const bool WasClosing=bClosing;
    bClosing=false;bInputLocked=false;SavedController.Reset();SavedWorld.Reset();SavedFocus.Reset();
    if(WasClosing)OnJournalClosed.Broadcast();
}
void UTGQuestJournalPresenter::PlayerControllerChanged(APlayerController* NewController)
{
    if(Journal)CloseJournal();if(bClosing)RestoreInput();
    Super::PlayerControllerChanged(NewController);
}
void UTGQuestJournalPresenter::Deinitialize()
{
    if(Journal)CloseJournal();if(bClosing||bInputLocked)RestoreInput();
    Super::Deinitialize();
}
