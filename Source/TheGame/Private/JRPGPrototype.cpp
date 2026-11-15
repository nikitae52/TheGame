#include "JRPGPrototype.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "TGExplorationCameraComponent.h"
#include "TGClickNavigationComponent.h"
#include "TGExplorationHUDSubsystem.h"
#include "Engine/LocalPlayer.h"

#include "TGHexGridManager.h"
#include "TGPlayerController.h"
#include "TGUnit.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogJRPGPrototype, Log, All);

namespace JRPGPrototype
{
    const FName ExplorationMap(TEXT("/Game/Prototype/Maps/L_Exploration"));
    const FName BattleMap(TEXT("/Game/TopDown/Lvl_TopDown"));
    const FName TrainingEncounter(TEXT("TrainingGuard"));
}

void UJRPGPrototypeGameInstance::Init()
{
    Super::Init();
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("JRPGSmokeTest")))
    {
        SmokeStart = FPlatformTime::Seconds();
        SmokeStageStart = SmokeStart;
        UE_LOG(LogJRPGPrototype, Display, TEXT("SMOKE_TEST_START"));
        SmokeTicker = FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateUObject(this, &ThisClass::SmokeTick), 0.0f);
    }
#endif
}

void UJRPGPrototypeGameInstance::Shutdown()
{
    FTSTicker::GetCoreTicker().RemoveTicker(SmokeTicker);
    Super::Shutdown();
}

bool UJRPGPrototypeGameInstance::BeginEncounter(FName Id, AActor* Traveller)
{
    if (!Traveller || Id.IsNone() || bInBattle || bTransitioning || IsDefeated(Id)) return false;
    ActiveEncounter = Id;
    ReturnMap = FName(*UGameplayStatics::GetCurrentLevelName(this, true));
    ReturnTransform = Traveller->GetActorTransform();
    ReturnExplorationView = FTGExplorationViewState();
    if (APlayerController* PC = GetFirstLocalPlayerController())
    {
        ReturnCamera = PC->GetControlRotation();
        if (UTGExplorationCameraComponent* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>())
        {
            ReturnExplorationView = Camera->CaptureViewState();
            Camera->EndOrbit();
        }
        PC->StopMovement();
        if (UTGClickNavigationComponent* Navigation = PC->FindComponentByClass<UTGClickNavigationComponent>())
            Navigation->CancelClickMovement();
        if (PC->GetPawn()) PC->GetPawn()->ConsumeMovementInputVector();
        PC->SetIgnoreMoveInput(true);
        PC->SetIgnoreLookInput(true);
    }
    if (ACharacter* Character = Cast<ACharacter>(Traveller))
        Character->GetCharacterMovement()->StopMovementImmediately();
    bHasReturn = true;
    bInBattle = true;
    UE_LOG(LogJRPGPrototype, Display, TEXT("ENCOUNTER_START id=%s return=%s position=%s"),
        *Id.ToString(), *ReturnMap.ToString(), *ReturnTransform.GetLocation().ToString());
    Travel(JRPGPrototype::BattleMap);
    return true;
}

void UJRPGPrototypeGameInstance::Travel(FName Map)
{
    bTransitioning = true;
    if (APlayerController* PC = GetFirstLocalPlayerController())
        if (auto* HUD = UTGExplorationHUDLibrary::GetPresenter(PC)) HUD->HideHUD();
    RemoveOverlay();
    FTimerHandle Handle;
    GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Map]()
    {
        UGameplayStatics::OpenLevel(this, Map);
    }), 0.15f, false);
}

void UJRPGPrototypeGameInstance::ExplorationReady(bool bShowExplorationOverlay)
{
    bInBattle = false;
    bTransitioning = false;
    APlayerController* PC = GetFirstLocalPlayerController();
    const bool bRestoreReturn = bHasReturn && PC && PC->GetPawn()
        && ReturnMap == FName(*UGameplayStatics::GetCurrentLevelName(this, true));
    if (PC)
    {
        UTGExplorationCameraComponent* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>();
        FTGExplorationViewState View = bRestoreReturn ? ReturnExplorationView
            : (Camera ? Camera->CaptureViewState() : FTGExplorationViewState());
        if (bRestoreReturn)
        {
            PC->GetPawn()->SetActorTransform(ReturnTransform, false, nullptr, ETeleportType::TeleportPhysics);
            PC->SetControlRotation(ReturnCamera);
            if (ACharacter* Character = Cast<ACharacter>(PC->GetPawn()))
                Character->GetCharacterMovement()->StopMovementImmediately();
        }
        PC->ResetIgnoreMoveInput();
        PC->ResetIgnoreLookInput();
        PC->bShowMouseCursor = false;
        PC->SetInputMode(FInputModeGameOnly());
        if (Camera && View.bValid) Camera->RestoreViewState(View);
        if (bRestoreReturn) bHasReturn = false;
    }
    const bool bHUDShown = PC && UTGExplorationHUDLibrary::GetPresenter(PC)
        && UTGExplorationHUDLibrary::GetPresenter(PC)->ShowHUD(PC);
    if (bShowExplorationOverlay && !bHUDShown) ShowOverlay(false);
    else RemoveOverlay();
    UE_LOG(LogJRPGPrototype, Display, TEXT("EXPLORATION_READY victories=%d restored=%d topdown=%d"),
        VictoryCount, bRestoreReturn, PC && PC->FindComponentByClass<UTGExplorationCameraComponent>()
            ? PC->FindComponentByClass<UTGExplorationCameraComponent>()->bTopDownCameraEnabled : false);
}

void UJRPGPrototypeGameInstance::BattleReady()
{
    bInBattle = true;
    bTransitioning = false;
    ShowOverlay(true);
    UE_LOG(LogJRPGPrototype, Display, TEXT("BATTLE_READY id=%s"), *ActiveEncounter.ToString());
}

void UJRPGPrototypeGameInstance::AutoVictory()
{
    // The transition guard makes double clicks and late callbacks harmless.
    if (!bInBattle || bTransitioning) return;
    if (!bHasReturn)
    {
        ReturnMap = JRPGPrototype::ExplorationMap;
        ActiveEncounter = JRPGPrototype::TrainingEncounter;
    }
    if (!DefeatedEncounters.Contains(ActiveEncounter))
    {
        DefeatedEncounters.Add(ActiveEncounter);
        ++VictoryCount;
    }
    if (ATGPlayerController* PC = Cast<ATGPlayerController>(GetFirstLocalPlayerController()))
    {
        PC->GetWorldTimerManager().ClearTimer(PC->BattleStartTimerHandle);
        PC->GlobalTurnQueue.Empty();
        PC->ActiveUnit = nullptr;
        PC->SelectedUnit = nullptr;
        PC->bIsPlayerTurn = false;
        PC->SetActorTickEnabled(false);
    }
    TArray<AActor*> Units;
    UGameplayStatics::GetAllActorsOfClass(this, ATGUnit::StaticClass(), Units);
    for (AActor* Unit : Units) Unit->SetActorTickEnabled(false);
    UE_LOG(LogJRPGPrototype, Display, TEXT("AUTO_VICTORY id=%s victories=%d"), *ActiveEncounter.ToString(), VictoryCount);
    Travel(ReturnMap);
}

void UJRPGPrototypeGameInstance::ResetEncounter()
{
    if (bInBattle || bTransitioning) return;
    DefeatedEncounters.Remove(JRPGPrototype::TrainingEncounter);
    bHasReturn = false;
    Travel(JRPGPrototype::ExplorationMap);
}

void UJRPGPrototypeGameInstance::RemoveOverlay()
{
    if (Overlay) Overlay->RemoveFromParent();
    Overlay = nullptr;
}

void UJRPGPrototypeGameInstance::ShowOverlay(bool Battle)
{
    RemoveOverlay();
    APlayerController* PC = GetFirstLocalPlayerController();
    if (!PC || !PC->IsLocalController()) return;
    Overlay = CreateWidget<UJRPGPrototypeWidget>(PC);
    Overlay->bBattle = Battle;
    Overlay->AddToViewport(100);
}

void AJRPGExplorationGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    // Cloth component classes must be registered before loading the Character Blueprint.
    DefaultPawnClass = LoadClass<APawn>(nullptr, TEXT("/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer.BP_Gilbert_LocomotionPlayer_C"));
    PlayerControllerClass = LoadClass<APlayerController>(nullptr, TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.BP_ThirdPersonPlayerController_C"));
    Super::InitGame(MapName, Options, ErrorMessage);
}

void AJRPGExplorationGameMode::BeginPlay()
{
    Super::BeginPlay();
    // Player and template input setup complete before restoration and UI creation.
    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        if (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>()) GI->ExplorationReady(bShowExplorationOverlay);
    }), 0.25f, false);
}

void AJRPGPrototypeBattleGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    DefaultPawnClass = LoadClass<APawn>(nullptr, TEXT("/Game/Blueprints/BP_RTSCamera.BP_RTSCamera_C"));
    PlayerControllerClass = LoadClass<APlayerController>(nullptr, TEXT("/Game/Blueprints/BP_TGPlayerController.BP_TGPlayerController_C"));
    Super::InitGame(MapName, Options, ErrorMessage);
}

void AJRPGPrototypeBattleGameMode::BeginPlay()
{
    Super::BeginPlay();
    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        if (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>()) GI->BattleReady();
    }), 0.4f, false);
}

AJRPGWorldEnemy::AJRPGWorldEnemy()
{
    PrimaryActorTick.bCanEverTick = false;
    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("EncounterTrigger"));
    RootComponent = Trigger;
    Trigger->SetSphereRadius(95.f);
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Trigger->SetGenerateOverlapEvents(true);
    Appearance = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("EnemyMesh"));
    Appearance->SetupAttachment(Trigger);
    Appearance->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Appearance->SetRelativeLocation(FVector(0, 0, -95));
    Appearance->SetRelativeRotation(FRotator(0, 90, 0));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"));
    Appearance->SetSkeletalMeshAsset(Mesh.Object);
    Appearance->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    Appearance->AnimationData.AnimToPlay = Idle.Object;
    Appearance->AnimationData.bSavedLooping = true;
    Appearance->AnimationData.bSavedPlaying = true;
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("EnemyLabel"));
    Label->SetupAttachment(Trigger);
    Label->SetRelativeLocation(FVector(0, 0, 125));
    Label->SetRelativeRotation(FRotator(0, 180, 0));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(23);
    Label->SetTextRenderColor(FColor(255, 95, 75));
    Label->SetText(FText::FromString(TEXT("TRAINING GUARD")));
}

void AJRPGWorldEnemy::BeginPlay()
{
    Super::BeginPlay();
    if (const auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>(); GI && GI->IsDefeated(EncounterId))
    {
        Destroy();
        return;
    }
    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Prototype/Materials/M_Enemy")))
        for (int32 Index = 0; Index < Appearance->GetNumMaterials(); ++Index) Appearance->SetMaterial(Index, Material);
    OnActorBeginOverlap.AddDynamic(this, &ThisClass::HandleOverlap);
}

void AJRPGWorldEnemy::HandleOverlap(AActor* OverlappedActor, AActor* OtherActor)
{
    if (OtherActor != UGameplayStatics::GetPlayerPawn(this, 0)) return;
    if (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>()) GI->BeginEncounter(EncounterId, OtherActor);
}

TSharedRef<SWidget> UJRPGPrototypeWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("PrototypeWidgetTree"));
    auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WidgetTree->RootWidget = Root;
    auto* Panel = WidgetTree->ConstructWidget<UBorder>();
    Panel->SetBrushColor(FLinearColor(0.025f, 0.035f, 0.055f, 0.94f));
    Panel->SetPadding(FMargin(22));
    auto* CanvasSlot = Root->AddChildToCanvas(Panel);
    CanvasSlot->SetAnchors(bBattle ? FAnchors(1, 0) : FAnchors(0, 0));
    CanvasSlot->SetAlignment(bBattle ? FVector2D(1, 0) : FVector2D(0, 0));
    CanvasSlot->SetPosition(bBattle ? FVector2D(-24, 24) : FVector2D(24, 24));
    CanvasSlot->SetSize(FVector2D(400, bBattle ? 185 : 220));
    auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
    Panel->SetContent(Stack);
    auto AddText = [this, Stack](const FString& Text, int32 Size, FLinearColor Color)
    {
        auto* Block = WidgetTree->ConstructWidget<UTextBlock>();
        Block->SetText(FText::FromString(Text));
        auto Font = Block->GetFont(); Font.Size = Size; Block->SetFont(Font);
        Block->SetColorAndOpacity(FSlateColor(Color));
        Block->SetAutoWrapText(true);
        Stack->AddChildToVerticalBox(Block)->SetPadding(FMargin(0, 0, 0, 9));
    };
    const auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>();
    const bool Won = GI && GI->IsDefeated(JRPGPrototype::TrainingEncounter);
    AddText(bBattle ? TEXT("ТЕСТОВЫЙ БОЙ") : (Won ? TEXT("ПОБЕДА! ВЫ ВЕРНУЛИСЬ В МИР") : TEXT("ПУТЕШЕСТВИЕ")),
        20, FLinearColor(0.9f, 0.78f, 0.45f));
    AddText(bBattle ? TEXT("Тактическая арена. Кнопка завершит бой победой и вернёт вас в мир.") :
        (Won ? TEXT("Враг побеждён. Позиция сохранена.\nWASD — движение · мышь — камера") :
        TEXT("WASD — движение · Shift — бег\nПодойдите к красному стражу впереди.")), 15, FLinearColor(0.86f, 0.9f, 0.94f));
    if (bBattle || Won)
    {
        UButton* Button = WidgetTree->ConstructWidget<UButton>();
        Button->SetBackgroundColor(bBattle ? FLinearColor(0.15f, 0.56f, 0.32f) : FLinearColor(0.2f, 0.3f, 0.4f));
        auto* Caption = WidgetTree->ConstructWidget<UTextBlock>();
        Caption->SetText(FText::FromString(bBattle ? TEXT("АВТОПОБЕДА — ВЕРНУТЬСЯ В МИР") : TEXT("ПОВТОРИТЬ ТЕСТ · НАЖМИТЕ TAB ДЛЯ КУРСОРА")));
        auto Font = Caption->GetFont(); Font.Size = bBattle ? 15 : 11; Caption->SetFont(Font);
        Cast<UButtonSlot>(Button->AddChild(Caption))->SetPadding(FMargin(8, 11));
        Stack->AddChildToVerticalBox(Button);
        if (bBattle)
        {
            VictoryButton = Button;
            Button->OnClicked.AddDynamic(this, &ThisClass::HandleVictory);
        }
        else Button->OnClicked.AddDynamic(this, &ThisClass::HandleReset);
    }
    return Super::RebuildWidget();
}

void UJRPGPrototypeWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    APlayerController* PC = GetOwningPlayer();
    if (UTGQuestJournalLibrary::IsJournalOpen(PC)) return;
    if (!bBattle && PC && PC->WasInputKeyJustPressed(EKeys::Tab))
    {
        PC->bShowMouseCursor = !PC->bShowMouseCursor;
        if (PC->bShowMouseCursor)
        {
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(Mode);
        }
        else PC->SetInputMode(FInputModeGameOnly());
    }
}

void UJRPGPrototypeWidget::HandleVictory()
{
    if (VictoryButton) VictoryButton->SetIsEnabled(false);
    if (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>()) GI->AutoVictory();
}

void UJRPGPrototypeWidget::HandleReset()
{
    if (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>()) GI->ResetEncounter();
}

void UJRPGPrototypeWidget::ClickVictoryForTest()
{
    if (VictoryButton) VictoryButton->OnClicked.Broadcast();
}

bool UJRPGPrototypeGameInstance::SmokeTick(float DeltaSeconds)
{
    if (bSmokeFinished) return false;
    const double Now = FPlatformTime::Seconds();
    if (Now - SmokeStart > 300)
    {
        FinishSmokeTest(false, FString::Printf(TEXT("Timeout at stage %d"), SmokeStage));
        return false;
    }
    UWorld* World = GetWorld();
    APlayerController* PC = GetFirstLocalPlayerController();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (Now - LastSmokeLog > 5)
    {
        LastSmokeLog = Now;
        UE_LOG(LogJRPGPrototype, Display, TEXT("SMOKE_STAGE %d world=%s pawn=%s overlay=%d transition=%d position=%s"),
            SmokeStage, *GetNameSafe(World), *GetNameSafe(Pawn), Overlay != nullptr, bTransitioning,
            Pawn ? *Pawn->GetActorLocation().ToString() : TEXT("none"));
    }
    if (!World || !Pawn || bTransitioning || !Overlay) return true;
    const bool Exploration = World->GetMapName().Contains(TEXT("L_Exploration"));
    if (FParse::Param(FCommandLine::Get(), TEXT("JRPGCapture")))
    {
        if (World->GetTimeSeconds() < 3.f) return true;
        const FString CaptureName = FString::Printf(TEXT("%s_%d"), Exploration ? TEXT("World") : TEXT("Battle"), VictoryCount);
        if (!SmokeCaptures.Contains(CaptureName))
        {
            const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/Prototype")));
            IFileManager::Get().MakeDirectory(*Folder, true);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder, CaptureName + TEXT(".png")), true, false);
            SmokeCaptures.Add(CaptureName);
            return true;
        }
    }
    if ((SmokeStage == 0 || SmokeStage == 3) && Exploration && !bInBattle)
    {
        const ACharacter* Character = Cast<ACharacter>(Pawn);
        if (!Character || !Character->GetMesh()->GetAnimInstance())
        {
            FinishSmokeTest(false, TEXT("GilbertLumi animated Character missing"));
            return false;
        }
        TArray<AActor*> Enemies;
        UGameplayStatics::GetAllActorsOfClass(World, AJRPGWorldEnemy::StaticClass(), Enemies);
        if (Enemies.Num() != 1)
        {
            FinishSmokeTest(false, TEXT("Expected one encounter enemy"));
            return false;
        }
        Pawn->AddMovementInput(FVector::ForwardVector, 1.f);
    }
    if ((SmokeStage == 0 || SmokeStage == 3) && !Exploration && bInBattle)
    {
        TArray<AActor*> Grids, Units;
        UGameplayStatics::GetAllActorsOfClass(World, ATGHexGridManager::StaticClass(), Grids);
        UGameplayStatics::GetAllActorsOfClass(World, ATGUnit::StaticClass(), Units);
        if (Grids.Num() != 1 || Units.Num() < 2 || !Cast<ATGPlayerController>(PC))
        {
            FinishSmokeTest(false, TEXT("Original tactical grid/controller/units missing"));
            return false;
        }
        Overlay->ClickVictoryForTest();
        AutoVictory(); // A duplicate request must not apply the result twice.
        SmokeStage = SmokeStage == 0 ? 1 : 4;
        SmokeStageStart = Now;
    }
    if ((SmokeStage == 1 || SmokeStage == 4) && Exploration && !bInBattle)
    {
        TArray<AActor*> Enemies;
        UGameplayStatics::GetAllActorsOfClass(World, AJRPGWorldEnemy::StaticClass(), Enemies);
        const int32 ExpectedWins = SmokeStage == 1 ? 1 : 2;
        if (Enemies.Num() != 0 || VictoryCount != ExpectedWins ||
            FVector::Dist(Pawn->GetActorLocation(), ReturnTransform.GetLocation()) > 15.f || PC->IsMoveInputIgnored())
        {
            FinishSmokeTest(false, TEXT("Return state/position/input or single-result guard failed"));
            return false;
        }
        SmokeStage = SmokeStage == 1 ? 2 : 5;
        SmokeStageStart = Now;
    }
    if (SmokeStage == 2 && Now - SmokeStageStart > 1.0)
    {
        ResetEncounter();
        SmokeStage = 3;
    }
    if (SmokeStage == 5 && Now - SmokeStageStart > 1.0)
    {
        FinishSmokeTest(true, TEXT("Two real overlap -> tactical battle -> UI autovictory -> restored world cycles; duplicate result rejected"));
        return false;
    }
    return true;
}

void UJRPGPrototypeGameInstance::FinishSmokeTest(bool Passed, const FString& Detail)
{
    bSmokeFinished = true;
    const FString Report = FString::Printf(TEXT("{\n  \"passed\": %s,\n  \"victories\": %d,\n  \"stage\": %d,\n  \"detail\": \"%s\"\n}\n"),
        Passed ? TEXT("true") : TEXT("false"), VictoryCount, SmokeStage, *Detail);
    FFileHelper::SaveStringToFile(Report, *FPaths::Combine(FPaths::ProjectDir(), TEXT("docs/runtime_validation.json")));
    UE_LOG(LogJRPGPrototype, Display, TEXT("SMOKE_TEST %s: %s"), Passed ? TEXT("PASSED") : TEXT("FAILED"), *Detail);
    FPlatformMisc::RequestExitWithStatus(false, Passed ? 0 : 1);
}
