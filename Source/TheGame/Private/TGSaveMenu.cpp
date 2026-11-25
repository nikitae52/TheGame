#include "TGSaveMenu.h"
#include "TGCampaignSave.h"
#include "TGExplorationHUDSubsystem.h"
#include "TGExplorationCameraComponent.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "JRPGPrototype.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/InputComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "InputCoreTypes.h"

namespace
{
    UTGCampaignSaveSubsystem* Saves(const UObject* Context)
    {auto* GI=UGameplayStatics::GetGameInstance(Context);return GI?GI->GetSubsystem<UTGCampaignSaveSubsystem>():nullptr;}
}
UTGSaveMenuWidget::UTGSaveMenuWidget(const FObjectInitializer& Initializer):Super(Initializer){SetIsFocusable(true);}
void UTGSaveMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();
    Btn_Slot1->OnClicked.AddUniqueDynamic(this,&ThisClass::Slot1);Btn_Slot2->OnClicked.AddUniqueDynamic(this,&ThisClass::Slot2);
    Btn_Slot3->OnClicked.AddUniqueDynamic(this,&ThisClass::Slot3);Btn_Quick->OnClicked.AddUniqueDynamic(this,&ThisClass::Quick);
    Btn_Save->OnClicked.AddUniqueDynamic(this,&ThisClass::Save);Btn_Load->OnClicked.AddUniqueDynamic(this,&ThisClass::Load);
    Btn_Close->OnClicked.AddUniqueDynamic(this,&ThisClass::Close);Btn_MainMenu->OnClicked.AddUniqueDynamic(this,&ThisClass::MainMenu);
    Btn_Confirm->OnClicked.AddUniqueDynamic(this,&ThisClass::Confirm);Btn_Cancel->OnClicked.AddUniqueDynamic(this,&ThisClass::Cancel);
    ConfirmPanel->SetVisibility(ESlateVisibility::Collapsed);
}
void UTGSaveMenuWidget::Configure(bool bOnlyLoad)
{
    bLoadOnly=bOnlyLoad;
    Text_Title->SetText(bLoadOnly?NSLOCTEXT("SaveUI","LoadTitle","Завантаження гри"):NSLOCTEXT("SaveUI","Title","Збереження та завантаження"));
    Btn_Save->SetVisibility(bLoadOnly?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    Btn_MainMenu->SetVisibility(bLoadOnly?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    SetMessage(NSLOCTEXT("SaveUI","Choose","Оберіть слот."));RefreshSlots();SelectSlot(0);
}
FName UTGSaveMenuWidget::SelectedSlot() const
{static const FName Ids[]={TEXT("Manual1"),TEXT("Manual2"),TEXT("Manual3"),TEXT("Quick")};return Ids[FMath::Clamp(SelectedIndex,0,3)];}
void UTGSaveMenuWidget::SetMessage(FText Message){if(Text_Message)Text_Message->SetText(Message);}
void UTGSaveMenuWidget::SelectSlot(int32 Index)
{
    if(Confirmation!=EConfirm::None)return;
    SelectedIndex=FMath::Clamp(Index,0,3);RefreshSlots();
    UButton* Buttons[]={Btn_Slot1,Btn_Slot2,Btn_Slot3,Btn_Quick};Buttons[SelectedIndex]->SetUserFocus(GetOwningPlayer());
}
void UTGSaveMenuWidget::RefreshSlots()
{
    auto* System=Saves(this);if(!System)return;
    const auto Slots=System->GetMenuSlots();
    UButton* Buttons[]={Btn_Slot1,Btn_Slot2,Btn_Slot3,Btn_Quick};UTextBlock* Labels[]={Text_Slot1,Text_Slot2,Text_Slot3,Text_Quick};
    const bool bConfirming=Confirmation!=EConfirm::None;
    for(int32 I=0;I<4;++I)
    {
        const FText Name=I==3?NSLOCTEXT("SaveUI","Quick","Швидке збереження"):
            FText::Format(NSLOCTEXT("SaveUI","Manual","Ручне збереження {0}"),FText::AsNumber(I+1));
        Labels[I]->SetText(FText::Format(NSLOCTEXT("SaveUI","Slot","{0}\n{1}"),Name,Slots[I].Details));
        Buttons[I]->SetBackgroundColor(I==SelectedIndex?FLinearColor(.44f,.31f,.12f,1):FLinearColor(.10f,.15f,.22f,1));
        Buttons[I]->SetIsEnabled(!bConfirming && !System->IsBusy());
    }
    Btn_Save->SetIsEnabled(!bConfirming && System->CanSaveCampaign());Btn_Save->SetToolTipText(System->GetSaveUnavailableReason());
    Btn_Load->SetIsEnabled(!bConfirming && !System->IsBusy() && Slots[SelectedIndex].bLoadable);
    Btn_Close->SetIsEnabled(!bConfirming);Btn_MainMenu->SetIsEnabled(!bConfirming);
}
void UTGSaveMenuWidget::Ask(EConfirm Mode,FText Text)
{
    Confirmation=Mode;ConfirmedSlot=SelectedSlot();Text_Confirm->SetText(Text);
    ConfirmPanel->SetVisibility(ESlateVisibility::Visible);RefreshSlots();Btn_Cancel->SetUserFocus(GetOwningPlayer());
}
void UTGSaveMenuWidget::Cancel()
{Confirmation=EConfirm::None;ConfirmPanel->SetVisibility(ESlateVisibility::Collapsed);RefreshSlots();Btn_Close->SetUserFocus(GetOwningPlayer());}
void UTGSaveMenuWidget::Save()
{
    auto* System=Saves(this);if(!System)return;
    if(!System->CanSaveCampaign()){SetMessage(System->GetSaveUnavailableReason());return;}
    if(System->GetSlotInfo(SelectedSlot()).bExists)Ask(EConfirm::Overwrite,NSLOCTEXT("SaveUI","Overwrite","Цей слот уже зайнятий. Перезаписати збереження?"));
    else System->SaveCampaign(SelectedSlot());
}
void UTGSaveMenuWidget::Load()
{
    if(!bLoadOnly)Ask(EConfirm::Load,NSLOCTEXT("SaveUI","Discard","Завантажити гру? Поточний незбережений прогрес буде втрачено."));
    else if(auto* System=Saves(this))System->LoadCampaign(SelectedSlot());
}
void UTGSaveMenuWidget::Close(){if(auto* Owner=UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer()))Owner->CloseMenu();}
void UTGSaveMenuWidget::MainMenu(){Ask(EConfirm::MainMenu,NSLOCTEXT("SaveUI","ExitMenu","Вийти до головного меню? Незбережений прогрес буде втрачено."));}
void UTGSaveMenuWidget::Confirm()
{
    const auto Mode=Confirmation;const FName Id=ConfirmedSlot;Cancel();
    if(auto* System=Saves(this))
    {if(Mode==EConfirm::Overwrite)System->SaveCampaign(Id);else if(Mode==EConfirm::Load)System->LoadCampaign(Id);}
    if(Mode==EConfirm::MainMenu)if(auto* Owner=UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer()))Owner->ReturnToMainMenu();
}
FReply UTGSaveMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(Event.GetKey()==EKeys::Escape || Event.GetKey()==EKeys::F6)
    {if(Confirmation!=EConfirm::None)Cancel();else Close();return FReply::Handled();}
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}

UTGSaveMenuPresenter* UTGSaveMenuLibrary::GetPresenter(APlayerController* PC)
{return PC && PC->GetLocalPlayer()?PC->GetLocalPlayer()->GetSubsystem<UTGSaveMenuPresenter>():nullptr;}
bool UTGSaveMenuLibrary::OpenSaveLoadMenu(APlayerController* PC,bool bLoadOnly)
{auto* Owner=GetPresenter(PC);return Owner && Owner->OpenMenu(bLoadOnly);}
UTGSaveMenuPresenter::UTGSaveMenuPresenter()
{
    MenuClass=TSoftClassPtr<UTGSaveMenuWidget>(FSoftObjectPath(TEXT("/Game/Prototype/UI/Save/WBP_SaveLoadMenu.WBP_SaveLoadMenu_C")));
    StatusClass=TSoftClassPtr<UTGSaveStatusWidget>(FSoftObjectPath(TEXT("/Game/Prototype/UI/Save/WBP_SaveStatus.WBP_SaveStatus_C")));
}
void UTGSaveMenuPresenter::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);FWorldDelegates::OnWorldBeginTearDown.AddUObject(this,&ThisClass::WorldTearDown);
    if(auto* System=GetLocalPlayer()->GetGameInstance()->GetSubsystem<UTGCampaignSaveSubsystem>())System->OnOperationFinished.AddUniqueDynamic(this,&ThisClass::OperationFinished);
}
void UTGSaveMenuPresenter::DetachShortcuts()
{
    if(ShortcutInput)
    {if(auto* PC=BoundController.Get())PC->PopInputComponent(ShortcutInput);ShortcutInput->DestroyComponent();ShortcutInput=nullptr;}
    BoundController.Reset();
}
void UTGSaveMenuPresenter::AttachShortcuts(APlayerController* PC)
{
    DetachShortcuts();if(!PC || !PC->IsLocalController())return;
    BoundController=PC;ShortcutInput=NewObject<UInputComponent>(PC,TEXT("CampaignSaveInput"));ShortcutInput->RegisterComponent();
    ShortcutInput->Priority=100;
    ShortcutInput->BindKey(EKeys::Escape,IE_Pressed,this,&ThisClass::Escape).bExecuteWhenPaused=true;
    ShortcutInput->BindKey(EKeys::F6,IE_Pressed,this,&ThisClass::Escape).bExecuteWhenPaused=true;
    ShortcutInput->BindKey(EKeys::F5,IE_Pressed,this,&ThisClass::QuickSave).bExecuteWhenPaused=true;
    ShortcutInput->BindKey(EKeys::F9,IE_Pressed,this,&ThisClass::QuickLoad).bExecuteWhenPaused=true;
    PC->PushInputComponent(ShortcutInput);
}
void UTGSaveMenuPresenter::PlayerControllerChanged(APlayerController* NewController)
{
    CloseMenu(true);DetachShortcuts();Super::PlayerControllerChanged(NewController);
    if(NewController && NewController->GetWorld())
    {
        const TWeakObjectPtr<APlayerController> Controller=NewController;
        NewController->GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this,Controller]()
        {if(Controller.IsValid() && GetLocalPlayer()->GetPlayerController(GetWorld())==Controller.Get())AttachShortcuts(Controller.Get());}));
    }
}
void UTGSaveMenuPresenter::Deinitialize()
{
    FWorldDelegates::OnWorldBeginTearDown.RemoveAll(this);CloseMenu(true);DetachShortcuts();
    if(Status){Status->RemoveFromParent();Status=nullptr;}
    if(auto* System=GetLocalPlayer()->GetGameInstance()->GetSubsystem<UTGCampaignSaveSubsystem>())System->OnOperationFinished.RemoveDynamic(this,&ThisClass::OperationFinished);
    Super::Deinitialize();
}
void UTGSaveMenuPresenter::WorldTearDown(UWorld* World)
{
    if(MenuWorld.Get()==World)CloseMenu(true);
    if(Status && Status->GetWorld()==World){Status->RemoveFromParent();Status=nullptr;}
    if(BoundController.IsValid() && BoundController->GetWorld()==World)DetachShortcuts();
}
bool UTGSaveMenuPresenter::IsLoadOnly() const {return Menu && Menu->bLoadOnly;}
bool UTGSaveMenuPresenter::OpenMenu(bool bOnlyLoad)
{
    if(Menu)return true;
    auto* PC=GetLocalPlayer()->GetPlayerController(GetWorld());auto* System=Saves(PC);
    auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);const auto* GI=PC?PC->GetGameInstance<UJRPGPrototypeGameInstance>():nullptr;
    const auto* Camera=PC?PC->FindComponentByClass<UTGExplorationCameraComponent>():nullptr;
    if(!PC || !System || System->IsBusy() || (GI && GI->IsInBattle()) || (HUD && HUD->GetActiveMenu())
        || UTGQuestJournalLibrary::IsJournalOpen(PC) || (Camera && (Camera->GetContextMenu() || Camera->GetDialogueCamera()))
        || (!bOnlyLoad && (!HUD || !HUD->bHUDShown)))return false;
    RestoreInput();
    auto* Class=MenuClass.LoadSynchronous();if(!Class)return false;
    Menu=CreateWidget<UTGSaveMenuWidget>(PC,Class);if(!Menu)return false;
    if(Status){Status->RemoveFromParent();Status=nullptr;}
    MenuWorld=PC->GetWorld();Menu->AddToPlayerScreen(15000);InputState.CaptureAndLock(PC,Menu);
    bPausedByUs=!bOnlyLoad && !MenuWorld->IsPaused();if(bPausedByUs)PC->SetPause(true);
    Menu->Configure(bOnlyLoad);return true;
}
void UTGSaveMenuPresenter::CloseMenu(bool bImmediate)
{
    if(Menu){Menu->RemoveFromParent();Menu=nullptr;}
    if(auto* World=MenuWorld.Get())
    {
        World->GetTimerManager().ClearTimer(RestoreTimer);
        if(bPausedByUs)if(auto* PC=GetLocalPlayer()->GetPlayerController(World))PC->SetPause(false);
        bPausedByUs=false;
        if(!bImmediate){RestoreTimer=World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this,&ThisClass::RestoreInput));return;}
    }
    RestoreInput();
}
void UTGSaveMenuPresenter::RestoreInput()
{
    if(auto* World=MenuWorld.Get())World->GetTimerManager().ClearTimer(RestoreTimer);
    InputState.Restore();MenuWorld.Reset();
}
void UTGSaveMenuPresenter::Escape()
{
    if(Menu){CloseMenu();return;}
    OpenMenu(false);
}
void UTGSaveMenuPresenter::QuickSave(){if(auto* System=Saves(this))System->SaveCampaign(TEXT("Quick"));}
void UTGSaveMenuPresenter::QuickLoad(){if(auto* System=Saves(this))System->LoadCampaign(TEXT("Quick"));}
void UTGSaveMenuPresenter::ReturnToMainMenu()
{CloseMenu(true);UGameplayStatics::OpenLevel(this,TEXT("/Game/Intro/L_MainMenu"),true);}
void UTGSaveMenuPresenter::OperationFinished(bool bSuccess,FText Message)
{
    if(Menu){Menu->SetMessage(Message);Menu->RefreshSlots();return;}
    auto* PC=GetLocalPlayer()->GetPlayerController(GetWorld());if(!PC)return;
    if(!Status)
    {auto* Class=StatusClass.LoadSynchronous();if(!Class)return;Status=CreateWidget<UTGSaveStatusWidget>(PC,Class);}
    if(Status)
    {
        Status->Text_Message->SetText(Message);Status->SetIsFocusable(false);Status->SetVisibility(ESlateVisibility::HitTestInvisible);
        if(!Status->IsInViewport())Status->AddToPlayerScreen(11000);StatusSeconds=3;
    }
}
void UTGSaveMenuPresenter::Tick(float DeltaTime)
{
    if(Status)
    {
        StatusSeconds-=FMath::Clamp(DeltaTime,0.f,.25f);
        if(StatusSeconds<=0){Status->RemoveFromParent();Status=nullptr;}
    }
}
TStatId UTGSaveMenuPresenter::GetStatId() const {RETURN_QUICK_DECLARE_CYCLE_STAT(UTGSaveMenuPresenter,STATGROUP_Tickables);}
