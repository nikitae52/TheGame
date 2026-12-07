#include "TGExplorationCameraComponent.h"

#include "TGClickNavigationComponent.h"
#include "TGDialogue.h"
#include "TGRecruiter.h"
#include "TGEnemyHoverComponent.h"
#include "TGWorldContextMenu.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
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
    DialogueContextMenuClass=TSoftClassPtr<UTGWorldContextMenu>(FSoftObjectPath(TEXT("/Game/Prototype/UI/ContextMenu/WBP_NPCContextMenu.WBP_NPCContextMenu_C")));
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Outline(
        TEXT("/Game/Prototype/Interaction/M_EnemyHoverOutline.M_EnemyHoverOutline"));
    EnemyOutlineMaterial = Outline.Object;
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
    EndDialogueFocus(true);
    CloseContextMenuForExternalUI();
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
    EndDialogueFocus(true);
    CloseContextMenuForExternalUI();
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
    return !DialogueCamera && bTopDownCameraEnabled && PC && PC->IsLocalController() && !IsWorldUIBlocked()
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
    bRightMousePending = false;
    PressedTarget.Reset();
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

AActor* UTGExplorationCameraComponent::GetActorUnderCursor() const
{
    auto* PC = GetPlayerController();
    if (bOrbiting || !CanControlCamera(true)) return nullptr;
    FHitResult Hit;
    if (!PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit))
        return nullptr;
    return Hit.GetActor();
}

void UTGExplorationCameraComponent::UpdateWorldHover()
{
    AActor* Target = ContextMenu ? ContextTarget.Get() : GetActorUnderCursor();
    auto* Next = Cast<ATGInteractionNPC>(Target);
    const auto* Trader=Cast<ATGRecruiter>(Next);
    if (Next && !Next->Dialogue && !(Trader && Trader->bTradingEnabled)) Next = nullptr;
    if (HoveredNPC.Get() != Next)
    {
        if (HoveredNPC.IsValid()) HoveredNPC->SetInteractionHighlighted(false);
        HoveredNPC = Next;
        HoveredRecruiter = Cast<ATGRecruiter>(Next);
        if (Next) Next->SetInteractionHighlighted(true);
    }
    AActor* NextEnemy = Target && Target->FindComponentByClass<UTGEnemyHoverComponent>() ? Target : nullptr;
    if (HoveredEnemy.Get() != NextEnemy)
    {
        if (HoveredEnemy.IsValid())
            if (auto* Hover = HoveredEnemy->FindComponentByClass<UTGEnemyHoverComponent>()) Hover->SetHighlighted(false);
        HoveredEnemy = NextEnemy;
        if (NextEnemy)
        {
            NextEnemy->FindComponentByClass<UTGEnemyHoverComponent>()->SetHighlighted(true);
            if (!EnemyOutline && EnemyOutlineMaterial)
            {
                // Controllers are hidden actors: their scene components fail ShouldRender().
                EnemyOutline = NewObject<UPostProcessComponent>(GetPlayerController()->GetPawn(), NAME_None, RF_Transient);
                EnemyOutline->bUnbound = true;
                EnemyOutline->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, EnemyOutlineMaterial));
                EnemyOutline->RegisterComponentWithWorld(GetWorld());
            }
        }
        if (EnemyOutline) EnemyOutline->bEnabled = NextEnemy != nullptr;
    }
}

void UTGExplorationCameraComponent::BeginRightMouseAction()
{
    if (!CanControlCamera(true)) return;
    auto* PC = GetPlayerController();
    if (!PC->GetMousePosition(RightMouseStart.X, RightMouseStart.Y)) return;
    bRightMousePending = true;
    AActor* Target = GetActorUnderCursor();
    const auto* Recruiter = Cast<ATGRecruiter>(Target);
    const auto* NPC = Cast<ATGInteractionNPC>(Target);
    PressedTarget = Target && ((Recruiter && Recruiter->bTradingEnabled) || (NPC && NPC->Dialogue)
        || Target->FindComponentByClass<UTGEnemyHoverComponent>()) ? Target : nullptr;
}

void UTGExplorationCameraComponent::EndRightMouseAction()
{
    auto* PC = GetPlayerController();
    FVector2D Mouse = FVector2D::ZeroVector;
    AActor* Target = PressedTarget.Get();
    const bool bClick = bRightMousePending && PC && PC->GetMousePosition(Mouse.X, Mouse.Y)
        && FVector2D::Distance(Mouse, RightMouseStart) < RightMouseDragThreshold
        && Target && Target == GetActorUnderCursor();
    EndOrbit();
    if (bClick) ShowContextMenuForTarget(Target, Mouse);
}

void UTGExplorationCameraComponent::ShowContextMenuForTarget(AActor* Target, FVector2D ScreenPosition)
{
    if (Cast<ATGInteractionNPC>(Target) && !Cast<ATGRecruiter>(Target))
    {
        if (auto* Class = DialogueContextMenuClass.LoadSynchronous())
            ActivateContextMenu(Target, CreateWidget<UTGWorldContextMenu>(GetPlayerController(), Class), ScreenPosition);
    }
    else if (bUseBlueprintContextMenu && OnContextMenuRequested.IsBound())
        OnContextMenuRequested.Broadcast(Target, ScreenPosition);
    else OpenContextMenu(Target, ScreenPosition);
}

void UTGExplorationCameraComponent::RetargetOrDismissContextMenu()
{
    auto* PC = GetPlayerController();
    FHitResult Hit;
    FVector2D Mouse;
    if (!ContextMenu || !PC || !PC->GetMousePosition(Mouse.X, Mouse.Y)
        || !PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit)
        || Hit.GetActor() == ContextTarget.Get())
    {
        CloseContextMenu();
        return;
    }
    const TWeakObjectPtr<AActor> Target = Hit.GetActor();
    if (!Target.IsValid() || (!Cast<ATGInteractionNPC>(Target.Get()) && !Target->FindComponentByClass<UTGEnemyHoverComponent>()))
    {
        CloseContextMenu();
        return;
    }
    CloseContextMenuForExternalUI();
    // The removed popup can remain in Slate's hit test grid until the next frame.
    ContextRestoreTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
        [this, Target, Mouse]()
        {
            if (!ContextMenu && Target.IsValid() && CanControlCamera(false))
                ShowContextMenuForTarget(Target.Get(), Mouse);
        }));
}

void UTGExplorationCameraComponent::OpenContextMenu(AActor* Target, FVector2D ScreenPosition)
{
    auto* Widget = CreateWidget<UTGWorldContextMenu>(GetPlayerController());
    ActivateContextMenu(Target, Widget, ScreenPosition);
}

bool UTGExplorationCameraComponent::ActivateContextMenu(AActor* Target, UTGWorldContextMenu* Widget, FVector2D ScreenPosition)
{
    if (!IsValid(Target) || !IsValid(Widget) || !CanControlCamera(false)) return false;
    const auto* Recruiter = Cast<ATGRecruiter>(Target);
    const auto* NPC = Cast<ATGInteractionNPC>(Target);
    const auto* Enemy = Target->FindComponentByClass<UTGEnemyHoverComponent>();
    const bool bRecruit = Recruiter && Recruiter->bTradingEnabled;
    const bool bTalk = NPC && NPC->Dialogue && NPC->DialogueWidgetClass;
    const bool bAttack = Enemy && Enemy->CanBeAttacked();
    if (!bRecruit && !bTalk && !bAttack) return false;
    CloseContextMenuForExternalUI();
    auto* PC = GetPlayerController();
    ContextMenu = Widget;
    ContextTarget = Target;
    ContextMenu->Configure(Target, ScreenPosition, bAttack, bRecruit, bTalk);
    ContextMenu->OnActionChosen.AddUObject(this, &ThisClass::HandleContextAction);
    ContextMenu->OnCloseRequested.AddUObject(this, &ThisClass::CloseContextMenu);
    ContextMenu->AddToPlayerScreen(12000);
    // GameAndUI lets V reach the controller; world movement remains blocked by the lease.
    ContextInput.CaptureAndLock(PC, ContextMenu, true);
    return true;
}

void UTGExplorationCameraComponent::ExecuteContextAction() { HandleContextAction(); }

void UTGExplorationCameraComponent::ExecuteDialogueAction()
{
    if (ContextMenu && Cast<ATGInteractionNPC>(ContextTarget.Get())) CloseContextMenuInternal(true, false, true);
}

void UTGExplorationCameraComponent::HandleContextAction()
{
    CloseContextMenuInternal(true, false);
}

void UTGExplorationCameraComponent::CloseContextMenu()
{
    CloseContextMenuInternal(false, false);
}

void UTGExplorationCameraComponent::CloseContextMenuForExternalUI(UUserWidget* IncomingWidget)
{
    if (ContextMenu && ContextMenu == IncomingWidget) return;
    CloseContextMenuInternal(false, true);
}

void UTGExplorationCameraComponent::CloseContextMenuInternal(bool bExecuteAction, bool bImmediate, bool bDialogue)
{
    const TWeakObjectPtr<AActor> ChosenTarget = bExecuteAction ? ContextTarget : TWeakObjectPtr<AActor>();
    if (ContextMenu)
    {
        ContextMenu->OnActionChosen.RemoveAll(this);
        ContextMenu->OnCloseRequested.RemoveAll(this);
        ContextMenu->RemoveFromParent();
        ContextMenu = nullptr;
    }
    ContextTarget.Reset();
    auto* World = GetWorld();
    if (World) World->GetTimerManager().ClearTimer(ContextRestoreTimer);
    if (bImmediate || !World)
    {
        ContextInput.Restore();
        return;
    }
    // Finish the UI mouse-up before restoring world commands and dispatching the choice.
    ContextRestoreTimer = World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
        [this, ChosenTarget, bDialogue]()
        {
            ContextInput.Restore();
            auto* PC = GetPlayerController();
            AActor* Target = ChosenTarget.Get();
            if (!bTopDownCameraEnabled || !PC || !Target || Target->GetWorld() != GetWorld()) return;
            if (auto* Navigation = PC->FindComponentByClass<UTGClickNavigationComponent>())
            {
                if (auto* Recruiter = Cast<ATGRecruiter>(Target))
                {
                    if (bDialogue) Navigation->TryTalkToRecruiter(Recruiter);
                    else Navigation->TryInteractWithRecruiter(Recruiter);
                }
                else if(auto* NPC=Cast<ATGInteractionNPC>(Target))Navigation->TryTalkToNPC(NPC);
                else Navigation->TryAttackEnemy(Target);
            }
        }));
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
    if (ContextMenu)
    {
        const auto* GI = GetWorld()->GetGameInstance<UJRPGPrototypeGameInstance>();
        if (!bTopDownCameraEnabled || !ContextTarget.IsValid() || (GI && GI->IsInBattle())
            || (FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive()))
            CloseContextMenuForExternalUI();
    }
    UpdateWorldHover();
    if (DialogueCamera) { TickDialogueCamera(DeltaTime); return; }
    if (!bTopDownCameraEnabled) return;
    if (IsWorldUIBlocked())
    {
        // Do not replace a modal UIOnly mode with GameAndUI while aborting a drag.
        StopOrbit(false);
        return;
    }
    APlayerController* PC = GetPlayerController();
    if (bRightMousePending && PC)
    {
        const ULocalPlayer* LP = PC->GetLocalPlayer();
        const FViewport* Viewport = LP && LP->ViewportClient ? LP->ViewportClient->Viewport : nullptr;
        FVector2D Mouse;
        if (!PC->IsInputKeyDown(EKeys::RightMouseButton) || (Viewport && !Viewport->HasFocus()))
            StopOrbit(true); // Lost release / focus must never dispatch an interaction.
        else if (PC->GetMousePosition(Mouse.X, Mouse.Y)
            && FVector2D::Distance(Mouse, RightMouseStart) >= RightMouseDragThreshold)
        {
            const FVector2D Start = RightMouseStart;
            bRightMousePending = false;
            PressedTarget.Reset();
            if (BeginOrbit()) CursorBeforeOrbit = Start;
        }
    }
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
    ReleaseDialogueCamera(true);
    CloseContextMenuForExternalUI();
    if (HoveredNPC.IsValid()) HoveredNPC->SetInteractionHighlighted(false);
    HoveredNPC.Reset();
    HoveredRecruiter.Reset();
    if (HoveredEnemy.IsValid())
        if (auto* Hover = HoveredEnemy->FindComponentByClass<UTGEnemyHoverComponent>()) Hover->SetHighlighted(false);
    HoveredEnemy.Reset();
    if (EnemyOutline) { EnemyOutline->DestroyComponent(); EnemyOutline = nullptr; }
    StopOrbit(false);
    if (IsValid(CameraBoom)) CameraBoom->RemoveTickPrerequisiteComponent(this);
    Super::EndPlay(EndPlayReason);
}
