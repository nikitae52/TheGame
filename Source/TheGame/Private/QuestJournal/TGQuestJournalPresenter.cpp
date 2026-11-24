#include "QuestJournal/TGQuestJournalPresenter.h"

#include "TGPlayerController.h"
#include "TGQuest.h"
#include "Engine/GameInstance.h"
#include "TGExplorationHUDSubsystem.h"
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
void UTGQuestJournalPresenter::HandleOpenRequested(){if(Journal)CloseJournal();else OpenJournal();}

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
    if(auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC))HUD->CloseMenuForTravel();
    Journal=NewJournal;
    Journal->OnCloseRequested.AddUniqueDynamic(this,&ThisClass::HandleCloseRequested);
    Journal->AddToPlayerScreen(9000);
    InputState.CaptureAndLock(PC,Journal);
    Journal->OnShowCompletedChanged.AddUniqueDynamic(this,&ThisClass::ChangeCompletedFilter);
    if(auto* Quests=GetWorld()->GetGameInstance()->GetSubsystem<UTGQuestSubsystem>())
        Quests->OnQuestsChanged.AddUniqueDynamic(this,&ThisClass::RefreshQuests);
    RefreshQuests();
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
    ClosingJournal->OnShowCompletedChanged.RemoveDynamic(this,&ThisClass::ChangeCompletedFilter);
    if(auto* World=GetWorld())if(auto* GI=World->GetGameInstance())
        if(auto* Quests=GI->GetSubsystem<UTGQuestSubsystem>())Quests->OnQuestsChanged.RemoveDynamic(this,&ThisClass::RefreshQuests);
    ClosingJournal->RemoveFromParent();
    // Keep UIOnly until the closing mouse-up has completed its route. No click-through.
    if(auto* World=InputState.GetWorld())RestoreTimer=World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this,&ThisClass::RestoreInput));
    else RestoreInput();
}
void UTGQuestJournalPresenter::RestoreInput()
{
    if(auto* World=InputState.GetWorld())World->GetTimerManager().ClearTimer(RestoreTimer);
    InputState.Restore();
    const bool WasClosing=bClosing;
    bClosing=false;
    if(WasClosing)OnJournalClosed.Broadcast();
}

void UTGQuestJournalPresenter::ChangeCompletedFilter(bool bChecked) { bShowCompleted=bChecked;RefreshQuests(); }
void UTGQuestJournalPresenter::RefreshQuests()
{
    if(!Journal || !GetWorld())return;
    if(auto* Quests=GetWorld()->GetGameInstance()->GetSubsystem<UTGQuestSubsystem>())
    {
        const FName Selected=Journal->SelectedQuestId;
        const auto Entries=Quests->GetJournalEntries(bShowCompleted);
        Journal->SetQuestEntries(Entries);Journal->SetShowCompletedChecked(bShowCompleted);
        if(!Journal->SetSelectedQuestId(Selected) && !Entries.IsEmpty())Journal->SetSelectedQuestId(Entries[0].QuestId);
    }
}
void UTGQuestJournalPresenter::CloseForTravel()
{
    if(Journal)CloseJournal();
    if(bClosing)RestoreInput();
}
void UTGQuestJournalPresenter::PlayerControllerChanged(APlayerController* NewController)
{
    if(Journal)CloseJournal();if(bClosing)RestoreInput();
    Super::PlayerControllerChanged(NewController);
}
void UTGQuestJournalPresenter::Deinitialize()
{
    if(Journal)CloseJournal();if(bClosing)RestoreInput();
    Super::Deinitialize();
}
