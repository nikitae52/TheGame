#include "QuestJournal/TGQuestJournalPreview.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ATGQuestJournalPreviewGameMode::ATGQuestJournalPreviewGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> Pawn(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
    if(Pawn.Class)DefaultPawnClass=Pawn.Class;
    static ConstructorHelpers::FClassFinder<APlayerController> Controller(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController"));
    if(Controller.Class)PlayerControllerClass=Controller.Class;
}
void ATGQuestJournalPreviewActor::BeginPlay()
{
    Super::BeginPlay();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC||!PC->IsLocalController())return;
    auto* Presenter=UTGQuestJournalLibrary::GetPresenter(PC);if(!Presenter)return;
    Presenter->OnJournalOpened.AddUniqueDynamic(this,&ThisClass::JournalOpened);
    Presenter->OnJournalClosed.AddUniqueDynamic(this,&ThisClass::Closed);
    // This HUD exists only in the isolated preview level. The actual project HUD is untouched.
    PreviewHUD=CreateWidget<UTGQuestJournalPreviewHUD>(PC,UTGQuestJournalPreviewHUD::StaticClass());
    if(!PreviewHUD)return;
    auto* Tree=NewObject<UWidgetTree>(PreviewHUD);PreviewHUD->WidgetTree=Tree;
    auto* Root=Tree->ConstructWidget<UCanvasPanel>();Tree->RootWidget=Root;
    if(auto* Class=LoadClass<UUserWidget>(nullptr,TEXT("/Game/UI/OpenWorld/WBP_OpenWorldUI.WBP_OpenWorldUI_C")))
    {
        auto* OpenWorldUI=CreateWidget<UUserWidget>(PC,Class);
        auto* SlotUI=Root->AddChildToCanvas(OpenWorldUI);SlotUI->SetAnchors(FAnchors(0,0,1,1));SlotUI->SetOffsets(FMargin(0));
    }
    for(int32 I=0;I<2;++I)
    {
        auto* Btn=Tree->ConstructWidget<UButton>();auto* Label=Tree->ConstructWidget<UTextBlock>();
        Label->SetText(FText::FromString(I?TEXT("Background HUD probe (bottom)"):TEXT("Background HUD probe (right)")));
        Btn->AddChild(Label);Btn->OnClicked.AddDynamic(this,&ThisClass::BackgroundClicked);
        auto* BtnSlot=Root->AddChildToCanvas(Btn);BtnSlot->SetAnchors(I?FAnchors(.45f,.9f):FAnchors(.72f,.3f));BtnSlot->SetPosition(FVector2D::ZeroVector);BtnSlot->SetSize(FVector2D(320,48));
    }
    PreviewHUD->AddToPlayerScreen(100);
    PC->bShowMouseCursor=true;
    FInputModeGameAndUI Input;Input.SetHideCursorDuringCapture(false);Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Input);
    FTimerHandle Handle;GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(this,[PC]{UTGQuestJournalLibrary::OpenJournal(PC);}),1.f,false);
}
void ATGQuestJournalPreviewActor::JournalOpened(UTGQuestJournalWidget* Journal)
{
    if(DemoData){Journal->SetQuestEntries(DemoData->Entries);Journal->SetSelectedQuestId(DemoData->SelectedId);}
    Journal->SetShowCompletedChecked(true);
    Journal->OnQuestSelected.AddUniqueDynamic(this,&ThisClass::Selected);
    Journal->OnShowCompletedChanged.AddUniqueDynamic(this,&ThisClass::Checked);
}
void ATGQuestJournalPreviewActor::BackgroundClicked(){++BackgroundClicks;}
void ATGQuestJournalPreviewActor::Selected(FName){++SelectionEvents;}
void ATGQuestJournalPreviewActor::Checked(bool){++CheckboxEvents;}
void ATGQuestJournalPreviewActor::Closed(){++CloseEvents;}
void ATGQuestJournalPreviewActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if(auto* Presenter=UTGQuestJournalLibrary::GetPresenter(UGameplayStatics::GetPlayerController(this,0)))
    {
        Presenter->OnJournalOpened.RemoveDynamic(this,&ThisClass::JournalOpened);
        Presenter->OnJournalClosed.RemoveDynamic(this,&ThisClass::Closed);Presenter->CloseJournal();
    }
    if(PreviewHUD)PreviewHUD->RemoveFromParent();
    Super::EndPlay(Reason);
}
