#include "TGSaveMenu.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "TGCampaignSave.h"
#include "TGSettingsText.h"
#include "TGSettingsWidget.h"
#include "TGExplorationHUDSubsystem.h"
#include "TGExplorationCameraComponent.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "JRPGPrototype.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/InputComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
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

TSharedRef<SWidget> UTGDefeatMenuWidget::RebuildWidget()
{
    if(!WidgetTree) WidgetTree=NewObject<UWidgetTree>(this,TEXT("DefeatWidgetTree"));
    if(WidgetTree->RootWidget) return Super::RebuildWidget();

    SetIsFocusable(true);
    auto* Root=WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget=Root;
    auto* Backdrop=WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor(.012f,.016f,.025f,.80f));
    auto* BackgroundSlot=Root->AddChildToCanvas(Backdrop);
    BackgroundSlot->SetAnchors(FAnchors(0.f,0.f,1.f,1.f));
    BackgroundSlot->SetOffsets(FMargin(0.f));

    auto* Panel=WidgetTree->ConstructWidget<UBorder>();
    Panel->SetBrushColor(FLinearColor(.028f,.039f,.056f,1.f));
    Panel->SetPadding(FMargin(36.f,30.f));
    auto* PanelSlot=Root->AddChildToCanvas(Panel);
    PanelSlot->SetAnchors(FAnchors(.5f));
    PanelSlot->SetAlignment(FVector2D(.5f));
    PanelSlot->SetAutoSize(true);
    auto* Stack=WidgetTree->ConstructWidget<UVerticalBox>();
    Panel->SetContent(Stack);

    auto Text=[this](const FText& Label,int32 Size,const FLinearColor& Color)
    {
        auto* Block=WidgetTree->ConstructWidget<UTextBlock>();
        Block->SetText(Label);
        Block->SetColorAndOpacity(FSlateColor(Color));
        Block->SetJustification(ETextJustify::Center);
        auto Font=Block->GetFont();Font.Size=Size;Block->SetFont(Font);
        return Block;
    };
    auto* Title=Text(NSLOCTEXT("SaveUI","DefeatTitle","Поразка"),36,FLinearColor(.95f,.63f,.49f));
    Stack->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f,0.f,0.f,20.f));
    const FLinearColor Foreground(.90f,.92f,.96f);
    auto Button=[this,Stack,&Text,&Foreground](FName Name,const FText& Label,const FLinearColor& Tint)
    {
        auto* Control=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name);
        Control->SetBackgroundColor(Tint);
        auto* ButtonSlot=CastChecked<UButtonSlot>(Control->AddChild(Text(Label,17,Foreground)));
        ButtonSlot->SetPadding(FMargin(28.f,12.f));
        Stack->AddChildToVerticalBox(Control)->SetPadding(FMargin(0.f,0.f,0.f,8.f));
        return Control;
    };
    LatestButton=Button(TEXT("Btn_LoadLatest"),NSLOCTEXT("SaveUI","DefeatLatest","Завантажити останнє збереження"),FLinearColor(.34f,.25f,.14f));
    ChooseButton=Button(TEXT("Btn_ChooseSave"),NSLOCTEXT("SaveUI","DefeatChoose","Вибрати збереження"),FLinearColor(.13f,.19f,.27f));
    MainMenuButton=Button(TEXT("Btn_DefeatMainMenu"),NSLOCTEXT("SaveUI","DefeatExit","До головного меню"),FLinearColor(.13f,.19f,.27f));
    LatestButton->OnClicked.AddUniqueDynamic(this,&ThisClass::LoadLatest);
    ChooseButton->OnClicked.AddUniqueDynamic(this,&ThisClass::ChooseSave);
    MainMenuButton->OnClicked.AddUniqueDynamic(this,&ThisClass::MainMenu);
    MessageText=Text(FText::GetEmpty(),14,FLinearColor(.79f,.82f,.88f));
    MessageText->SetWrapTextAt(380.f);
    Stack->AddChildToVerticalBox(MessageText);
    return Super::RebuildWidget();
}

void UTGDefeatMenuWidget::Refresh()
{
    auto* System=Saves(this);
    if(!System || !LatestButton) return;
    const bool bBusy=System->IsBusy();
    const bool bCanLoad=System->GetMenuSlots().ContainsByPredicate([](const FTGSaveSlotInfo& Info){return Info.bLoadable;});
    LatestButton->SetIsEnabled(bCanLoad && !bBusy);
    ChooseButton->SetIsEnabled(!bBusy);
    MainMenuButton->SetVisibility(!bCanLoad && !bBusy?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    SetMessage(bBusy?NSLOCTEXT("Save","Loading","Завантаження…"):
        (bCanLoad?FText::GetEmpty():NSLOCTEXT("Save","NoSaves","Збережень поки немає.")));
}

void UTGDefeatMenuWidget::SetMessage(const FText& Message)
{
    if(!MessageText) return;
    MessageText->SetText(Message);
    MessageText->SetVisibility(Message.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
}

void UTGDefeatMenuWidget::FocusAction()
{
    UButton* Action=LatestButton && LatestButton->GetIsEnabled()?LatestButton.Get():ChooseButton.Get();
    if(Action) Action->SetUserFocus(GetOwningPlayer());
}

void UTGDefeatMenuWidget::LoadLatest()
{
    if(auto* System=Saves(this);System && !System->IsBusy() && System->ContinueLatest()) Refresh();
}

void UTGDefeatMenuWidget::ChooseSave()
{
    if(auto* Owner=UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer())) Owner->OpenMenu(true);
}

void UTGDefeatMenuWidget::MainMenu()
{
    if(auto* Owner=UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer())) Owner->ReturnToMainMenu();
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
void UTGSaveMenuWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    UpdateWindowFit(Geometry.GetLocalSize().X);
    const auto UpdatePaper=[](UImage* Paper, FVector2D& LastSize)
    {
        if (!Paper) return;
        const FVector2D Size=Paper->GetCachedGeometry().GetLocalSize();
        if (Size.X <= 0 || Size.Y <= 0 || Size.Equals(LastSize)) return;
        if (auto* Material=Paper->GetDynamicMaterial())
        {
            Material->SetScalarParameterValue(TEXT("PanelWidth"),Size.X);
            Material->SetScalarParameterValue(TEXT("PanelHeight"),Size.Y);
            LastSize=Size;
        }
    };
    UpdatePaper(Paper_Main, MainPaperSize);
    UpdatePaper(Paper_Confirm, ConfirmPaperSize);
}

void UTGSaveMenuWidget::UpdateWindowFit(float ViewportWidth)
{
    if (ViewportWidth <= 0 || FMath::IsNearlyEqual(ViewportWidth,LastViewportWidth)) return;
    LastViewportWidth=ViewportWidth;
    if (auto* Fit=GetWidgetFromName(TEXT("WindowFit")))
        if (auto* CanvasSlot=Cast<UCanvasPanelSlot>(Fit->Slot))
        {
            const bool bNarrow=ViewportWidth < 1320.f;
            const FAnchors Area=!bLoadOnly ? FAnchors(.045f,.04f,.955f,.96f)
                : bNarrow ? FAnchors(.23f,.06f,.96f,.94f) : FAnchors(.305f,.05f,.695f,.95f);
            CanvasSlot->SetAnchors(Area);
        }
}

void UTGSaveMenuWidget::ConfigureActionRows()
{
    auto* Primary=Cast<UHorizontalBox>(GetWidgetFromName(TEXT("Actions")));
    auto* Secondary=Cast<UHorizontalBox>(GetWidgetFromName(TEXT("Footer")));
    if (!Primary || !Secondary) return;
    if (!bLoadOnly && !SettingsButton)
    {
        SettingsButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Settings"));
        SettingsButton->SetStyle(Btn_Close->GetStyle());
        SettingsButton->SetBackgroundColor(Btn_Close->GetBackgroundColor());
        auto* Caption = WidgetTree->ConstructWidget<UTextBlock>();
        Caption->SetText(TGSettingsText::Title());
        if (const auto* CloseLabel = Cast<UTextBlock>(GetWidgetFromName(TEXT("Text_Btn_Close"))))
        {
            Caption->SetFont(CloseLabel->GetFont());
            Caption->SetColorAndOpacity(CloseLabel->GetColorAndOpacity());
        }
        Caption->SetJustification(ETextJustify::Center);
        Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
        SettingsButton->SetContent(Caption);
        auto* ButtonSlot = Secondary->AddChildToHorizontalBox(SettingsButton);
        ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ButtonSlot->SetPadding(FMargin(8, 0, 0, 0));
        SettingsButton->OnClicked.AddDynamic(this, &ThisClass::OpenSettings);
    }
    if (auto* Row=bLoadOnly ? Primary : Secondary; Btn_Close->GetParent()!=Row)
    {
        Btn_Close->RemoveFromParent();
        auto* CloseSlot=Row->AddChildToHorizontalBox(Btn_Close);
        CloseSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        CloseSlot->SetPadding(bLoadOnly ? FMargin(8,0,0,0) : FMargin(0,0,8,0));
    }
    Secondary->SetVisibility(bLoadOnly ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    if (auto* LoadSlot=Cast<UHorizontalBoxSlot>(Btn_Load->Slot))
        LoadSlot->SetPadding(bLoadOnly ? FMargin(0,0,8,0) : FMargin(8,0,0,0));
    if (auto* Flow=GetWidgetFromName(TEXT("MainFlow")))
        if (auto* FlowSlot=Cast<UOverlaySlot>(Flow->Slot))
            FlowSlot->SetPadding(FMargin(35,bLoadOnly?88.f:74.f,35,bLoadOnly?42.f:31.f));
    for (int32 Index=1; Index<=4; ++Index)
        if (auto* RowSize=Cast<USizeBox>(GetWidgetFromName(FName(*FString::Printf(TEXT("SlotHeight_%d"),Index)))))
        {
            RowSize->SetHeightOverride(bLoadOnly?95.f:88.f);
            if (auto* RowSlot=Cast<UVerticalBoxSlot>(RowSize->Slot))
                RowSlot->SetPadding(FMargin(0,0,0,Index==4?0.f:bLoadOnly?14.f:12.f));
        }
    for (const TCHAR* Name : {TEXT("ButtonHeight_Load"),TEXT("ButtonHeight_Close")})
        if (auto* Height=Cast<USizeBox>(GetWidgetFromName(FName(Name))))
            Height->SetHeightOverride(bLoadOnly?72.f:65.f);
}

void UTGSaveMenuWidget::Configure(bool bOnlyLoad)
{
    bLoadOnly=bOnlyLoad;
    Text_Title->SetText(bLoadOnly
        ? NSLOCTEXT("SaveUI", "LoadTitle", "Завантаження гри")
        : NSLOCTEXT("SaveUI", "SaveLoadTitle", "Збереження та завантаження"));
    Btn_Save->SetVisibility(bLoadOnly?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    Btn_MainMenu->SetVisibility(bLoadOnly?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    ConfigureActionRows();
    LastViewportWidth=0.f;
    SetMessage(FText::GetEmpty());
    SelectSlot(0);
}
FName UTGSaveMenuWidget::SelectedSlot() const
{static const FName Ids[]={TEXT("Manual1"),TEXT("Manual2"),TEXT("Manual3"),TEXT("Quick")};return Ids[FMath::Clamp(SelectedIndex,0,3)];}
void UTGSaveMenuWidget::SetMessage(FText Message)
{
    if (!Text_Message) return;
    Text_Message->SetText(Message);
    Text_Message->SetVisibility(Message.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
}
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
        const auto& Info=Slots[I];
        Labels[I]->SetText(Info.bLoadable?Info.Location:Info.bExists?Info.Details:FText::GetEmpty());
        const FString Suffix=FString::FromInt(I+1);
        if (auto* Date=Cast<UTextBlock>(GetWidgetFromName(FName(*(TEXT("Date_")+Suffix)))))
        {
            Date->SetText(Info.bLoadable?FText::AsDateTime(Info.SavedAt,TEXT("dd.MM.yyyy, HH:mm"))
                : Info.bExists?FText::GetEmpty():NSLOCTEXT("SaveUI","EmptyLabel","Порожньо"));
            Date->SetColorAndOpacity(FSlateColor(Info.bLoadable?FLinearColor(.94f,.80f,.52f):FLinearColor(.46f,.43f,.36f)));
        }
        if (auto* Highlight=GetWidgetFromName(FName(*(TEXT("Selected_")+Suffix))))
            Highlight->SetVisibility(I==SelectedIndex?ESlateVisibility::HitTestInvisible:ESlateVisibility::Hidden);
        if (auto* Marker=GetWidgetFromName(FName(*(TEXT("Marker_")+Suffix))))
            Marker->SetVisibility(I==SelectedIndex?ESlateVisibility::HitTestInvisible:ESlateVisibility::Hidden);
        Buttons[I]->SetIsEnabled(!bConfirming && !System->IsBusy());
    }
    Btn_Save->SetIsEnabled(!bConfirming && System->CanSaveCampaign());Btn_Save->SetToolTipText(System->GetSaveUnavailableReason());
    const bool bLoadEnabled=!bConfirming && !System->IsBusy() && Slots[SelectedIndex].bLoadable;
    Btn_Load->SetIsEnabled(bLoadEnabled);
    if (auto* Caption=Cast<UTextBlock>(GetWidgetFromName(TEXT("Text_Btn_Load"))))
        Caption->SetColorAndOpacity(FSlateColor(bLoadEnabled?FLinearColor(.96f,.85f,.63f):FLinearColor(.48f,.42f,.33f)));
    Btn_Close->SetIsEnabled(!bConfirming);Btn_MainMenu->SetIsEnabled(!bConfirming);
}
void UTGSaveMenuWidget::Ask(EConfirm Mode,FText Text)
{
    Confirmation=Mode;ConfirmedSlot=SelectedSlot();Text_Confirm->SetText(Text);
    if (auto* Headline=Cast<UTextBlock>(GetWidgetFromName(TEXT("Text_ConfirmTitle"))))
    {
        const FText Title=Mode==EConfirm::Overwrite?NSLOCTEXT("SaveUI","OverwriteTitle","Перезапис збереження")
            : Mode==EConfirm::Load?NSLOCTEXT("SaveUI","LoadTitle","Завантаження гри")
            : NSLOCTEXT("SaveUI","ExitTitle","Вихід до головного меню");
        Headline->SetText(Title);
    }
    if (auto* Fit=GetWidgetFromName(TEXT("WindowFit"))) Fit->SetVisibility(ESlateVisibility::Hidden);
    ConfirmPanel->SetVisibility(ESlateVisibility::Visible);RefreshSlots();Btn_Cancel->SetUserFocus(GetOwningPlayer());
}
void UTGSaveMenuWidget::Cancel()
{
    Confirmation=EConfirm::None;
    ConfirmPanel->SetVisibility(ESlateVisibility::Collapsed);
    if (auto* Fit=GetWidgetFromName(TEXT("WindowFit"))) Fit->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    RefreshSlots();Btn_Close->SetUserFocus(GetOwningPlayer());
}
void UTGSaveMenuWidget::Save()
{
    auto* System=Saves(this);if(!System)return;
    if(!System->CanSaveCampaign()){SetMessage(System->GetSaveUnavailableReason());return;}
    if(System->GetSlotInfo(SelectedSlot()).bExists)Ask(EConfirm::Overwrite,NSLOCTEXT("SaveUI","OverwriteDetail","Попередній запис буде замінено."));
    else System->SaveCampaign(SelectedSlot());
}
void UTGSaveMenuWidget::Load()
{
    if(!bLoadOnly)Ask(EConfirm::Load,NSLOCTEXT("SaveUI","ProgressWarning","Незбережений прогрес буде втрачено."));
    else if(auto* System=Saves(this))System->LoadCampaign(SelectedSlot());
}
void UTGSaveMenuWidget::Close(){if(auto* Owner=UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer()))Owner->CloseMenu();}

void UTGSaveMenuWidget::OpenSettings()
{
    if (!bLoadOnly && Confirmation == EConfirm::None)
    {
        if (auto* Owner = UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer()))
        {
            Owner->OpenSettings();
        }
    }
}

void UTGSaveMenuWidget::FocusSettingsButton()
{
    if (SettingsButton)
    {
        SettingsButton->SetUserFocus(GetOwningPlayer());
    }
}
void UTGSaveMenuWidget::MainMenu(){Ask(EConfirm::MainMenu,NSLOCTEXT("SaveUI","ProgressWarning","Незбережений прогрес буде втрачено."));}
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
    CloseMenu(true);CloseDefeat();DetachShortcuts();Super::PlayerControllerChanged(NewController);
    if(NewController && NewController->GetWorld())
    {
        const TWeakObjectPtr<APlayerController> Controller=NewController;
        NewController->GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this,Controller]()
        {if(Controller.IsValid() && GetLocalPlayer()->GetPlayerController(GetWorld())==Controller.Get())AttachShortcuts(Controller.Get());}));
    }
}
void UTGSaveMenuPresenter::Deinitialize()
{
    FWorldDelegates::OnWorldBeginTearDown.RemoveAll(this);CloseMenu(true);CloseDefeat();DetachShortcuts();
    if(Status){Status->RemoveFromParent();Status=nullptr;}
    if(auto* System=GetLocalPlayer()->GetGameInstance()->GetSubsystem<UTGCampaignSaveSubsystem>())System->OnOperationFinished.RemoveDynamic(this,&ThisClass::OperationFinished);
    Super::Deinitialize();
}
void UTGSaveMenuPresenter::WorldTearDown(UWorld* World)
{
    if(MenuWorld.Get()==World)CloseMenu(true);
    if(DefeatMenu && DefeatMenu->GetWorld()==World)CloseDefeat();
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
    if(!PC || !System || System->IsBusy() || (GI && GI->IsInBattle() && (!bOnlyLoad || !GI->HasCampaignDefeat()))
        || (HUD && HUD->GetActiveMenu())
        || UTGQuestJournalLibrary::IsJournalOpen(PC) || (Camera && (Camera->GetContextMenu() || Camera->GetDialogueCamera()))
        || (!bOnlyLoad && (!HUD || !HUD->bHUDShown)))return false;
    RestoreInput();
    auto* Class=MenuClass.LoadSynchronous();if(!Class)return false;
    Menu=CreateWidget<UTGSaveMenuWidget>(PC,Class);if(!Menu)return false;
    if(Status){Status->RemoveFromParent();Status=nullptr;}
    MenuWorld=PC->GetWorld();Menu->AddToPlayerScreen(15000);InputState.CaptureAndLock(PC,Menu);
    if(DefeatMenu) DefeatMenu->SetVisibility(ESlateVisibility::Collapsed);
    bPausedByUs=!bOnlyLoad && !MenuWorld->IsPaused();if(bPausedByUs)PC->SetPause(true);
    Menu->Configure(bOnlyLoad);return true;
}
void UTGSaveMenuPresenter::CloseMenu(bool bImmediate)
{
    if (SettingsMenu)
    {
        SettingsMenu->RemoveFromParent();
        SettingsMenu = nullptr;
    }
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

void UTGSaveMenuPresenter::OpenSettings()
{
    const auto* System = Saves(this);
    if (!Menu || SettingsMenu || IsLoadOnly() || !System || System->IsBusy())
    {
        return;
    }
    SettingsMenu = CreateWidget<UTGSettingsWidget>(Menu->GetOwningPlayer());
    if (!SettingsMenu || !SettingsMenu->AddToPlayerScreen(15001))
    {
        SettingsMenu = nullptr;
        return;
    }
    SettingsMenu->OnClosed.BindUObject(this, &ThisClass::CloseSettings);
    Menu->SetVisibility(ESlateVisibility::Collapsed);
    SettingsMenu->FocusControls();
}

void UTGSaveMenuPresenter::CloseSettings()
{
    if (SettingsMenu)
    {
        SettingsMenu->RemoveFromParent();
        SettingsMenu = nullptr;
        Menu->SetVisibility(ESlateVisibility::Visible);
        Menu->FocusSettingsButton();
    }
}
void UTGSaveMenuPresenter::RestoreInput()
{
    if(auto* World=MenuWorld.Get())World->GetTimerManager().ClearTimer(RestoreTimer);
    const bool bReturningToDefeat=DefeatMenu && MenuWorld.IsValid();
    if(bReturningToDefeat)DefeatMenu->SetVisibility(ESlateVisibility::Visible);
    InputState.Restore();MenuWorld.Reset();
    if(bReturningToDefeat){DefeatMenu->Refresh();DefeatMenu->FocusAction();}
}
void UTGSaveMenuPresenter::ShowDefeat()
{
    if(DefeatMenu){DefeatMenu->Refresh();return;}
    auto* PC=GetLocalPlayer()->GetPlayerController(GetWorld());
    if(!PC)return;
    if(Status){Status->RemoveFromParent();Status=nullptr;}
    DefeatMenu=CreateWidget<UTGDefeatMenuWidget>(PC);
    if(!DefeatMenu)return;
    DefeatMenu->AddToPlayerScreen(14000);
    DefeatInputState.CaptureAndLock(PC,DefeatMenu);
    DefeatMenu->Refresh();DefeatMenu->FocusAction();
}
void UTGSaveMenuPresenter::CloseDefeat()
{
    if(DefeatMenu){DefeatMenu->RemoveFromParent();DefeatMenu=nullptr;}
    DefeatInputState.Restore();
}
void UTGSaveMenuPresenter::Escape()
{
    if (SettingsMenu) { CloseSettings(); return; }
    if(Menu){CloseMenu();return;}
    OpenMenu(false);
}
void UTGSaveMenuPresenter::QuickSave(){if(auto* System=Saves(this))System->SaveCampaign(TEXT("Quick"));}
void UTGSaveMenuPresenter::QuickLoad(){if(auto* System=Saves(this))System->LoadCampaign(TEXT("Quick"));}
void UTGSaveMenuPresenter::ReturnToMainMenu()
{
    CloseMenu(true);CloseDefeat();
    if(auto* GI=Cast<UJRPGPrototypeGameInstance>(GetLocalPlayer()->GetGameInstance());GI && GI->HasCampaignDefeat())
        GI->ClearCampaignSession();
    UGameplayStatics::OpenLevel(this,TEXT("/Game/Intro/L_MainMenu"),true);
}
void UTGSaveMenuPresenter::OperationFinished(bool bSuccess,FText Message)
{
    if(Menu){Menu->SetMessage(Message);Menu->RefreshSlots();return;}
    if(DefeatMenu){DefeatMenu->Refresh();DefeatMenu->SetMessage(Message);DefeatMenu->FocusAction();return;}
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
