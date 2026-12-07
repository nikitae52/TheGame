#include "TGExplorationHUDSubsystem.h"
#include "TGDialogue.h"
#include "TGTreasure.h"
#include "EngineUtils.h"

#include "JRPGPrototype.h"
#include "TGClickNavigationComponent.h"
#include "TGExplorationCameraComponent.h"
#include "TGExplorationMapWidget.h"
#include "TGExplorationMenuHost.h"
#include "TGHeroStateSubsystem.h"
#include "TGPlayerController.h"
#include "TGQuest.h"
#include "TGRecruiter.h"
#include "TGRecruitmentShopPresenter.h"
#include "TGSpell.h"
#include "TGUnit.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/InputComponent.h"
#include "Components/TextBlock.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
#include "TimerManager.h"
#include "Widgets/SWidget.h"
#include "Widgets/SViewport.h"

DEFINE_LOG_CATEGORY_STATIC(LogTGExplorationHUD, Log, All);

UTGExplorationHUDSubsystem::UTGExplorationHUDSubsystem()
{
    static ConstructorHelpers::FClassFinder<UUserWidget> HUD(TEXT("/Game/UI/OpenWorld/WBP_OpenWorldUI"));
    static ConstructorHelpers::FClassFinder<UUserWidget> Army(TEXT("/Game/UI/OpenWorld/Army/WBP_HeroArmyPanel"));
    OpenWorldHUDClass = HUD.Class;
    ArmyPanelClass = Army.Class;
    static ConstructorHelpers::FClassFinder<UUserWidget> Book(TEXT("/Game/UI/WBP_Spellbook"));
    static ConstructorHelpers::FClassFinder<UUserWidget> Shop(TEXT("/Game/UI/RecruitmentShop/WBP_RecruitmentShop"));
    SpellbookClass=Book.Class;RecruitmentClass=Shop.Class;
    TreasureFoundClass = TSoftClassPtr<UTGTreasureFoundWidget>(FSoftObjectPath(TEXT("/Game/Prototype/UI/Treasure/WBP_TreasureFound.WBP_TreasureFound_C")));
    static ConstructorHelpers::FObjectFinder<UTexture2D> EmptyArtwork(TEXT("/Game/UI/UI_Images/OpenWorldUI/ArmyUI/WBG_Темно-синя_шкіряна_вставка_з_квітковим_тисненням"));
    EmptyArmyPortrait=EmptyArtwork.Object;
}

void UTGExplorationHUDSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &ThisClass::OnWorldBeginTearDown);
}

bool UTGExplorationHUDSubsystem::ShowHUD(APlayerController* PC)
{
    if (!PC || PC->GetLocalPlayer() != GetLocalPlayer() || !PC->IsLocalController()
        || !PC->GetWorld() || !PC->GetWorld()->IsGameWorld()) return false;
    if (const auto* GI = PC->GetGameInstance<UJRPGPrototypeGameInstance>(); GI && GI->IsInBattle()) return false;
    if (OwnerController.Get() == PC && IsValid(OpenWorldHUD) && IsValid(ArmyPanel)
        && OpenWorldHUD->IsInViewport() && ArmyPanel->IsInViewport()) return true;
    HideHUD();
    if (!OpenWorldHUDClass || !ArmyPanelClass)
    {
        UE_LOG(LogTGExplorationHUD, Error, TEXT("Open-world HUD or army panel class is missing."));
        return false;
    }
    OwnerController = PC;
    OpenWorldHUD = CreateWidget<UUserWidget>(PC, OpenWorldHUDClass);
    ArmyPanel = CreateWidget<UUserWidget>(PC, ArmyPanelClass);
    if (!OpenWorldHUD || !ArmyPanel)
    {
        HideHUD();
        return false;
    }
    OpenWorldHUD->SetIsFocusable(false);
    OpenWorldHUD->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    ArmyPanel->SetIsFocusable(false);
    // Reset presentation before applying the current campaign's army snapshot.
    if (UFunction* Clear = ArmyPanel->FindFunction(TEXT("ClearAllSlots"))) ArmyPanel->ProcessEvent(Clear, nullptr);
    // Keep the journal/book launchers reachable above modal backdrops for repeated clicks.
    OpenWorldHUD->AddToPlayerScreen(10000);
    ArmyPanel->AddToPlayerScreen(20);
    if (!ApplyArmyPanelVisibility())
    {
        HideHUD();
        return false;
    }
    // Existing Construct also binds this. AddUniqueDynamic in the presenter prevents duplicates.
    UTGQuestJournalLibrary::BindOpenWorldJournalButton(OpenWorldHUD);
    if(auto* Button=Cast<UButton>(OpenWorldHUD->WidgetTree->FindWidget(TEXT("Btn_Spellbook"))))
        Button->OnClicked.AddUniqueDynamic(this,&ThisClass::ToggleSpellbook);
    MapButton = Cast<UButton>(OpenWorldHUD->WidgetTree->FindWidget(TEXT("Btn_Map")));
    if (MapButton)
    {
        MapButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleMap);
        MapButton->SetToolTipText(NSLOCTEXT("ExplorationMap", "Open", "Карта (M)"));
        UTGExplorationMapWidget::AttachMinimap(*OpenWorldHUD, *MapButton);
    }
    MapInput = NewObject<UInputComponent>(PC);
    MapInput->RegisterComponent();
    MapInput->BindKey(EKeys::M, IE_Pressed, this, &ThisClass::ToggleMap);
    PC->PushInputComponent(MapInput);
    bHUDShown = true;
    DigButton = Cast<UButton>(OpenWorldHUD->WidgetTree->FindWidget(TEXT("Btn_Dig")));
    if (DigButton)
    {
        FButtonStyle Style = DigButton->GetStyle();
        if (!Style.Disabled.GetResourceObject()) { Style.Disabled = Style.Normal; DigButton->SetStyle(Style); }
        DigButton->OnClicked.AddUniqueDynamic(this,&ThisClass::HandleDigClicked);
    }
    RefreshTreasureIndicators();
    ObservedHeroState=UTGHeroStateLibrary::GetHeroState(PC);
    if(auto* State=ObservedHeroState.Get())State->OnHeroStateChanged.AddUniqueDynamic(this,&ThisClass::RefreshHeroStatePresentation);
    if (auto* GI = PC->GetGameInstance())
        if (auto* Quests = GI->GetSubsystem<UTGQuestSubsystem>())
        {
            ObservedQuests = Quests;
            Quests->OnQuestsChanged.AddUniqueDynamic(this, &ThisClass::RefreshHeroStatePresentation);
        }
    RefreshHeroStatePresentation();
    SynchronizePointerMode();
    UE_LOG(LogTGExplorationHUD, Display, TEXT("EXPLORATION_HUD_SHOWN map=%s party_visible=%d"),
        *PC->GetWorld()->GetMapName(), bArmyPanelVisible);
    return true;
}

bool UTGExplorationHUDSubsystem::ApplyArmyPanelVisibility()
{
    UFunction* Function = ArmyPanel ? ArmyPanel->FindFunction(TEXT("SetPanelVisible")) : nullptr;
    FBoolProperty* Visible = Function ? FindFProperty<FBoolProperty>(Function, TEXT("Visible")) : nullptr;
    if (!Function || !Visible)
    {
        UE_LOG(LogTGExplorationHUD, Error, TEXT("Army panel is missing SetPanelVisible(Visible)."));
        return false;
    }
    FStructOnScope Parameters(Function);
    Visible->SetPropertyValue_InContainer(Parameters.GetStructMemory(), bArmyPanelVisible);
    ArmyPanel->ProcessEvent(Function, Parameters.GetStructMemory());
    return true;
}

void UTGExplorationHUDSubsystem::ReleasePointerLookLock()
{
    if (APlayerController* PC = OwnerController.Get(); PC && bOwnsPointerLookLock) PC->SetIgnoreLookInput(false);
    bOwnsPointerLookLock = false;
    bPointerFreed = false;
}

void UTGExplorationHUDSubsystem::HideHUD()
{
    bHUDShown=false;
    NextTreasureRefresh = 0;
    if (DigButton) DigButton->OnClicked.RemoveDynamic(this,&ThisClass::HandleDigClicked);
    DigButton = nullptr;
    if (MapButton) MapButton->OnClicked.RemoveDynamic(this, &ThisClass::ToggleMap);
    MapButton = nullptr;
    if (MapInput)
    {
        if (auto* PC = OwnerController.Get()) PC->PopInputComponent(MapInput);
        MapInput->DestroyComponent();
        MapInput = nullptr;
    }
    if (auto* PC = OwnerController.Get())
        for (TActorIterator<ATGBuriedTreasure> It(PC->GetWorld()); It; ++It) It->UpdatePresentation(false);
    bTreasureNearby = bCanDigTreasure = false;
    if(auto* State=ObservedHeroState.Get())State->OnHeroStateChanged.RemoveDynamic(this,&ThisClass::RefreshHeroStatePresentation);
    ObservedHeroState.Reset();
    if (auto* Quests = ObservedQuests.Get())
        Quests->OnQuestsChanged.RemoveDynamic(this, &ThisClass::RefreshHeroStatePresentation);
    ObservedQuests.Reset();
    CloseMenuForTravel();
    // Finish pending next-tick restoration while the old controller/world still exists.
    if (auto* Journal = GetLocalPlayer()->GetSubsystem<UTGQuestJournalPresenter>()) Journal->CloseForTravel();
    ReleasePointerLookLock();
    if (IsValid(OpenWorldHUD)) OpenWorldHUD->RemoveFromParent();
    if (IsValid(ArmyPanel)) ArmyPanel->RemoveFromParent();
    OpenWorldHUD = nullptr;
    ArmyPanel = nullptr;
    OwnerController.Reset();
    bHUDShown = false;
}

bool UTGExplorationHUDSubsystem::OpenMenu(TSubclassOf<UUserWidget> Class,FName CloseButton)
{
    auto* PC=OwnerController.Get();
    if(!bHUDShown||!PC||!Class)return false;
    if(const auto* GI=PC->GetGameInstance<UJRPGPrototypeGameInstance>();GI&&GI->IsInBattle())return false;
    if(auto* Journal=GetLocalPlayer()->GetSubsystem<UTGQuestJournalPresenter>())Journal->CloseForTravel();
    CloseMenu(); RestoreMenuInput();
    ActiveMenu=CreateWidget<UUserWidget>(PC,Class);
    MenuHost=CreateWidget<UTGExplorationMenuHost>(PC);
    if(!ActiveMenu||!MenuHost){CloseMenuForTravel();return false;}
    auto* Map = Cast<UTGExplorationMapWidget>(ActiveMenu);
    if (Map && !Map->InitializeMap()) { CloseMenuForTravel(); return false; }
    MenuHost->SetMenuContent(ActiveMenu, CloseButton, Map ? EKeys::M : FKey());
    MenuHost->OnCloseRequested.AddUObject(this,&ThisClass::CloseMenu);
    MenuHost->AddToPlayerScreen(9000);
    // These windows occupy the HUD corner; keep their text and actions unobscured.
    if ((Class == RecruitmentClass || Class == SpellbookClass || Class->IsChildOf(UTGDialogueWidget::StaticClass())
        || Class->IsChildOf(UTGTreasureFoundWidget::StaticClass())) && OpenWorldHUD)
        OpenWorldHUD->SetVisibility(ESlateVisibility::Collapsed);
    if(Class==SpellbookClass)
    {
        ActiveMenu->WidgetTree->ForEachWidgetAndDescendants([](UWidget* Widget)
        {
            if (auto* Button = Cast<UButton>(Widget); Button && Button->GetFName() == TEXT("Btn_SelectSpell"))
            {
                Button->SetIsEnabled(false);
                Button->SetVisibility(ESlateVisibility::HitTestInvisible);
            }
        });
    }
    MenuInput.CaptureAndLock(PC,MenuHost);
    RefreshHeroStatePresentation();
    return true;
}

void UTGExplorationHUDSubsystem::RefreshHeroStatePresentation()
{
    auto* State=ObservedHeroState.Get();
    if(!State)return;
    if(ArmyPanel)
    {
        if(auto* Clear=ArmyPanel->FindFunction(TEXT("ClearAllSlots")))ArmyPanel->ProcessEvent(Clear,nullptr);
        auto* Set=ArmyPanel->FindFunction(TEXT("SetSlotData"));
        auto* Index=Set?FindFProperty<FIntProperty>(Set,TEXT("SlotIndex")):nullptr;
        auto* Portrait=Set?FindFProperty<FObjectPropertyBase>(Set,TEXT("Portrait")):nullptr;
        auto* Count=Set?FindFProperty<FIntProperty>(Set,TEXT("UnitCount")):nullptr;
        auto* Occupied=Set?FindFProperty<FBoolProperty>(Set,TEXT("IsOccupied")):nullptr;
        if(Index&&Portrait&&Count&&Occupied)
        {
            const auto Army=State->GetArmy();
            for(int32 Slot=0;Slot<Army.Num();++Slot)
            {
                const auto* Row=State->FindUnitData(Army[Slot].UnitId);
                UTexture2D* EffectivePortrait = Row ? Row->Resolve(ArmyPanel->GetWorld()).Portrait : nullptr;
                FStructOnScope Params(Set);auto* Memory=Params.GetStructMemory();
                Index->SetPropertyValue_InContainer(Memory,Slot);
                // A missing unit portrait must not hide a real stack's count.
                Portrait->SetObjectPropertyValue_InContainer(Memory,EffectivePortrait?EffectivePortrait:EmptyArmyPortrait.Get());
                Count->SetPropertyValue_InContainer(Memory,Army[Slot].Count);
                Occupied->SetPropertyValue_InContainer(Memory,true);
                ArmyPanel->ProcessEvent(Set,Memory);
            }
        }
        else UE_LOG(LogTGExplorationHUD,Error,TEXT("Army panel is missing SetSlotData(SlotIndex,Portrait,UnitCount,IsOccupied)."));
    }
}

void UTGExplorationHUDSubsystem::ToggleSpellbook()
{
    if(ActiveMenu&&ActiveMenu->IsA(SpellbookClass)){CloseMenu();return;}
    OpenMenu(SpellbookClass,TEXT("Btn_CloseBook"));
}

void UTGExplorationHUDSubsystem::ToggleMap()
{
    if (Cast<UTGExplorationMapWidget>(ActiveMenu))
    {
        CloseMenu();
        return;
    }
    if (!ActiveMenu && CanUseHUDKeys())
        OpenMenu(UTGExplorationMapWidget::StaticClass(), TEXT("Btn_CloseMap"));
}

bool UTGExplorationHUDSubsystem::OpenRecruitment(AActor* Recruiter)
{
    auto* PC=OwnerController.Get();
    auto* Seller=Cast<ATGRecruiter>(Recruiter);
    if(!IsValid(Seller)||!Seller->bTradingEnabled||!PC||Recruiter->GetWorld()!=PC->GetWorld()||!PC->GetPawn())return false;
    // Use the existing NPC overlap reference, and reject stale references after leaving its zone.
    if(!Recruiter->IsOverlappingActor(PC->GetPawn()))return false;
    if(ActiveMenu&&ActiveMenu->IsA(RecruitmentClass)&&ShopPresenter&&ShopPresenter->IsForRecruiter(Seller))return true;
    auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>();
    const auto* Dialogue = Cast<UTGDialogueWidget>(ActiveMenu);
    const bool bKeepCamera = Camera && Camera->GetDialogueCamera() && Dialogue && Dialogue->SpeakerActor.Get()==Seller;
    TGuardValue<bool> PreserveCamera(bPreserveDialogueCamera,bKeepCamera);
    if(!OpenMenu(RecruitmentClass,TEXT("Btn_Close")))
    { if (bKeepCamera) Camera->EndDialogueFocus(false); return false; }
    ShopPresenter=NewObject<UTGRecruitmentShopPresenter>(this);
    if(!ShopPresenter->Initialize(ActiveMenu,PC,Seller))
    { CloseMenu(); if (bKeepCamera) Camera->EndDialogueFocus(false); return false; }
    return true;
}

bool UTGExplorationHUDSubsystem::OpenDialogue(ATGInteractionNPC* Recruiter)
{
    auto* PC = OwnerController.Get();
    FString Error;
    if (!IsValid(Recruiter) || !PC || !PC->GetPawn() || Recruiter->GetWorld() != PC->GetWorld()
        || !Recruiter->IsInInteractionRange(PC->GetPawn()) || !Recruiter->DialogueWidgetClass
        || !Recruiter->Dialogue || !Recruiter->Dialogue->ValidateDialogue(Error)) return false;
    if (auto* Existing = Cast<UTGDialogueWidget>(ActiveMenu); Existing && Existing->SpeakerActor.Get() == Recruiter)
        return true;
    if (!OpenMenu(Recruiter->DialogueWidgetClass, TEXT("Btn_Close"))) return false;
    auto* Widget = Cast<UTGDialogueWidget>(ActiveMenu);
    if (!Widget || !Widget->InitializeDialogue(Recruiter->Dialogue, Recruiter)) { CloseMenu(); return false; }
    if (auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>()) Camera->BeginDialogueFocus(Recruiter);
    return true;
}

bool UTGExplorationHUDSubsystem::CanUseDigButton() const
{
    const auto* PC = OwnerController.Get();
    const auto* Camera = PC ? PC->FindComponentByClass<UTGExplorationCameraComponent>() : nullptr;
    return bHUDShown && PC && PC->GetPawn() && !PC->GetWorld()->IsPaused() && !ActiveMenu
        && CanUseHUDKeys() && !(Camera && (Camera->GetContextMenu() || Camera->bOrbiting));
}

void UTGExplorationHUDSubsystem::RefreshTreasureIndicators()
{
    auto* PC = OwnerController.Get();
    const bool bAllowed = CanUseDigButton();
    bTreasureNearby = bCanDigTreasure = false;
    if (PC)
        for (TActorIterator<ATGBuriedTreasure> It(PC->GetWorld()); It; ++It)
        {
            const bool bDetected = bAllowed && It->CanBeDetectedBy(PC);
            It->UpdatePresentation(bDetected);
            bTreasureNearby |= bDetected;
            bCanDigTreasure |= bDetected && It->CanBeDugBy(PC);
        }
    if (DigButton)
    {
        DigButton->SetIsEnabled(bCanDigTreasure);
        DigButton->SetRenderOpacity(bCanDigTreasure ? 1.f : bTreasureNearby ? .75f : .4f);
        DigButton->SetToolTipText(bCanDigTreasure ? NSLOCTEXT("Treasure","Dig","Розкопати скарб поруч із героєм")
            : bTreasureNearby ? NSLOCTEXT("Treasure","Nearby","Скарб поруч. Підійдіть до золотого вогника.")
            : NSLOCTEXT("Treasure","NoTreasure","Поблизу немає скарбів"));
    }
}

void UTGExplorationHUDSubsystem::HandleDigClicked() { DigForTreasure(); }

bool UTGExplorationHUDSubsystem::DigForTreasure()
{
    if (!CanUseDigButton()) return false;
    auto* PC = OwnerController.Get();
    ATGBuriedTreasure* Target = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    for (TActorIterator<ATGBuriedTreasure> It(PC->GetWorld()); It; ++It)
    {
        const double Distance = FVector::DistSquared2D(PC->GetPawn()->GetActorLocation(),It->GetActorLocation());
        if (It->CanBeDugBy(PC) && (Distance < BestDistance || (Distance == BestDistance
            && Target && It->GetTreasureKey() < Target->GetTreasureKey()))) { Target = *It; BestDistance = Distance; }
    }
    if (!Target || !OpenMenu(TreasureFoundClass.LoadSynchronous(),TEXT("Btn_Close"))) return false;
    auto* Result = Cast<UTGTreasureFoundWidget>(ActiveMenu);
    const int64 Reward = Target->GoldAmount;
    if (!Result || !Target->TryCollect(PC)) { CloseMenu(); return false; }
    Result->SetGoldReward(Reward);
    RefreshTreasureIndicators();
    return true;
}

void UTGExplorationHUDSubsystem::CloseMenu()
{
    if(ShopPresenter){ShopPresenter->Shutdown();ShopPresenter=nullptr;}
    if(!MenuHost)return;
    if (!bPreserveDialogueCamera)
        if (auto* PC = OwnerController.Get())
            if (auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>()) Camera->EndDialogueFocus(false);
    auto* Closing=MenuHost.Get();MenuHost=nullptr;ActiveMenu=nullptr;
    if(OpenWorldHUD)OpenWorldHUD->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Closing->OnCloseRequested.RemoveAll(this);Closing->RemoveFromParent();
    // Keep UIOnly until the closing mouse-up has finished, avoiding a world click-through.
    if(auto* World=MenuInput.GetWorld())MenuRestoreTimer=World->GetTimerManager().SetTimerForNextTick(
        FTimerDelegate::CreateUObject(this,&ThisClass::RestoreMenuInput));
    else RestoreMenuInput();
}

void UTGExplorationHUDSubsystem::RestoreMenuInput()
{
    if(auto* World=MenuInput.GetWorld())World->GetTimerManager().ClearTimer(MenuRestoreTimer);
    MenuInput.Restore();
}

void UTGExplorationHUDSubsystem::CloseMenuForTravel()
{
    CloseMenu();RestoreMenuInput();
    if (auto* PC = OwnerController.Get())
        if (auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>()) Camera->EndDialogueFocus(true);
}

bool UTGExplorationHUDSubsystem::CanUseHUDKeys() const
{
    APlayerController* PC = OwnerController.Get();
    const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
    if (!bHUDShown || !PC || !LP || !LP->ViewportClient || LP->ViewportClient->IgnoreInput()) return false;
    if (const auto* Navigation = PC->FindComponentByClass<UTGClickNavigationComponent>(); Navigation && Navigation->bUIBlocked) return false;
    if (const auto* GI = PC->GetGameInstance<UJRPGPrototypeGameInstance>(); GI && GI->IsInBattle()) return false;
    if (const auto* Journal = GetLocalPlayer()->GetSubsystem<UTGQuestJournalPresenter>(); Journal && Journal->IsJournalOpen()) return false;
    if (FSlateApplication::IsInitialized())
    {
        TSharedPtr<SWidget> Focus = FSlateApplication::Get().GetUserFocusedWidget(LP->GetControllerId());
        if (Focus.IsValid() && Focus->GetTypeAsString().Contains(TEXT("EditableText"))) return false;
    }
    return true;
}

void UTGExplorationHUDSubsystem::ToggleArmyPanel()
{
    if (!CanUseHUDKeys() || !ArmyPanel) return;
    if (UFunction* Toggle = ArmyPanel->FindFunction(TEXT("TogglePanelVisible")))
    {
        ArmyPanel->ProcessEvent(Toggle, nullptr);
        bArmyPanelVisible = ArmyPanel->IsVisible();
    }
}

void UTGExplorationHUDSubsystem::SetPointerHeld(bool bHeld)
{
    APlayerController* PC = OwnerController.Get();
    if (!PC || !CanUseHUDKeys())
    {
        // Modal UI owns its own cursor and look lock; relinquish only our additional lock.
        ReleasePointerLookLock();
        return;
    }
    if (const auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>(); Camera && Camera->bTopDownCameraEnabled)
    {
        ReleasePointerLookLock();
        return;
    }
    if (!bHeld)
    {
        const bool bNeedsRecapture=bPointerFreed || PC->bShowMouseCursor;
        ReleasePointerLookLock();
        if (!bNeedsRecapture) return;
        PC->bShowMouseCursor = false;
        FInputModeGameOnly Mode;
        Mode.SetConsumeCaptureMouseDown(false);
        PC->SetInputMode(Mode);
    }
    else
    {
        if (bPointerFreed && PC->bShowMouseCursor) return;
        if (!bOwnsPointerLookLock) PC->SetIgnoreLookInput(true);
        bOwnsPointerLookLock=true;
        bPointerFreed = true;
        PC->bShowMouseCursor = true;
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Mode);
    }
}

void UTGExplorationHUDSubsystem::SynchronizePointerMode()
{
    auto* PC=OwnerController.Get();
    auto* LP=PC?PC->GetLocalPlayer():nullptr;
    const auto Viewport=LP&&LP->ViewportClient?LP->ViewportClient->GetGameViewportWidget():TSharedPtr<SViewport>();
    // Slate's platform modifiers survive FlushPressedKeys and UIOnly; they cover either Alt key.
    const bool bHeld=FSlateApplication::IsInitialized()&&FSlateApplication::Get().IsActive()
        &&Viewport.IsValid()&&Viewport->HasAnyUserFocusOrFocusedDescendants()
        &&FSlateApplication::Get().GetModifierKeys().IsAltDown();
    SetPointerHeld(bHeld);
}

void UTGExplorationHUDSubsystem::Tick(float DeltaTime)
{
    if (auto* Dialogue = Cast<UTGDialogueWidget>(ActiveMenu); Dialogue && !Dialogue->CanContinue()) CloseMenu();
    SynchronizePointerMode();
    if (auto* World = GetTickableGameObjectWorld(); World && World->GetTimeSeconds() >= NextTreasureRefresh)
    {
        NextTreasureRefresh = World->GetTimeSeconds()+.1;
        RefreshTreasureIndicators();
    }
}
bool UTGExplorationHUDSubsystem::IsTickable() const { return !IsTemplate()&&bHUDShown&&OwnerController.IsValid(); }
TStatId UTGExplorationHUDSubsystem::GetStatId() const
{ RETURN_QUICK_DECLARE_CYCLE_STAT(UTGExplorationHUDSubsystem,STATGROUP_Tickables); }
UWorld* UTGExplorationHUDSubsystem::GetTickableGameObjectWorld() const
{ return OwnerController.IsValid()?OwnerController->GetWorld():nullptr; }

void UTGExplorationHUDSubsystem::ResetPointerMode(APlayerController* PC)
{
    if (OwnerController.Get() == PC)
    {
        ReleasePointerLookLock();
        SynchronizePointerMode();
    }
}

void UTGExplorationHUDSubsystem::OnWorldBeginTearDown(UWorld* World)
{
    if (APlayerController* PC = OwnerController.Get(); PC && PC->GetWorld() == World) HideHUD();
}

void UTGExplorationHUDSubsystem::PlayerControllerChanged(APlayerController* NewController)
{
    if (OwnerController.Get() != NewController) HideHUD();
    Super::PlayerControllerChanged(NewController);
}

void UTGExplorationHUDSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldBeginTearDown.RemoveAll(this);
    HideHUD();
    Super::Deinitialize();
}

UTGExplorationHUDSubsystem* UTGExplorationHUDLibrary::GetPresenter(APlayerController* PC)
{
    return PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UTGExplorationHUDSubsystem>() : nullptr;
}

void UTGExplorationHUDLibrary::ToggleArmyPanel(APlayerController* PC)
{
    if (auto* Owner = GetPresenter(PC)) Owner->ToggleArmyPanel();
}

void UTGExplorationHUDLibrary::ResetPointerMode(APlayerController* PC)
{
    if (auto* Owner = GetPresenter(PC)) Owner->ResetPointerMode(PC);
}

TMap<FName, TSubclassOf<UTGSpell>> UTGExplorationHUDLibrary::GetSpellbookCatalog(APlayerController* PlayerController)
{
    if (const auto* BattleController = Cast<ATGPlayerController>(PlayerController))
        return BattleController->SpellDatabase;

    const UClass* BattleControllerClass = AJRPGPrototypeBattleGameMode::ResolveBattleControllerClass();
    const auto* Defaults = BattleControllerClass ? BattleControllerClass->GetDefaultObject<ATGPlayerController>() : nullptr;
    return Defaults ? Defaults->SpellDatabase : TMap<FName, TSubclassOf<UTGSpell>>();
}

bool UTGExplorationHUDLibrary::OpenRecruitment(APlayerController* PC,AActor* Recruiter)
{
    auto* Presenter=GetPresenter(PC);return Presenter&&Presenter->OpenRecruitment(Recruiter);
}

bool UTGExplorationHUDLibrary::OpenRecruitmentFromKeyboard(APlayerController* PC,AActor* Recruiter)
{
    const auto* Camera = PC ? PC->FindComponentByClass<UTGExplorationCameraComponent>() : nullptr;
    if (Camera && Camera->bTopDownCameraEnabled) return false;
    return OpenRecruitment(PC, Recruiter);
}
