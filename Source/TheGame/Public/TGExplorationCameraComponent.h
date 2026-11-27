#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGExplorationViewState.h"
#include "TGModalInputState.h"
#include "Camera/CameraTypes.h"
#include "TGExplorationCameraComponent.generated.h"

class APlayerController;
class USpringArmComponent;
class ATGRecruiter;
class ATGInteractionNPC;
class UMaterialInterface;
class UPostProcessComponent;
class UTGWorldHoverLabel;
class UTGWorldContextMenu;
class UUserWidget;
class ACameraActor;
class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTGExplorationViewRestored, const FTGExplorationViewState&, ViewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTGContextMenuRequested, AActor*, Target, FVector2D, ScreenPosition);

/** Zoom and RMB orbit for the existing top-down spring-arm camera. */
UCLASS(ClassGroup=(Camera), meta=(BlueprintSpawnableComponent))
class THEGAME_API UTGExplorationCameraComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTGExplorationCameraComponent();

    /** Called before the Blueprint changes the spring arm / control rotation for V. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    void PrepareViewToggle();

    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    FTGExplorationViewState CaptureViewState();

    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    void RestoreViewState(const FTGExplorationViewState& ViewState);

    /** Synchronizes the owning Blueprint's mode and saved third-person variables. */
    UPROPERTY(BlueprintAssignable, Category="Exploration|Camera")
    FTGExplorationViewRestored OnViewStateRestored;

    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    void SetTopDownCameraEnabled(bool bEnabled);

    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    void ZoomCamera(float WheelSteps);

    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    bool BeginOrbit();

    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    void EndOrbit();

    UFUNCTION(BlueprintCallable, Category="Exploration|Interaction")
    void BeginRightMouseAction();

    UFUNCTION(BlueprintCallable, Category="Exploration|Interaction")
    void EndRightMouseAction();

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Interaction")
    TWeakObjectPtr<ATGRecruiter> HoveredRecruiter;
    UPROPERTY(BlueprintReadOnly, Category="Exploration|Interaction") TWeakObjectPtr<ATGInteractionNPC> HoveredNPC;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Context Menu") TSoftClassPtr<UTGWorldContextMenu> DialogueContextMenuClass;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Interaction")
    TWeakObjectPtr<AActor> HoveredEnemy;

    UFUNCTION(BlueprintPure, Category="Exploration|Interaction")
    UTGWorldHoverLabel* GetHoverLabel() const { return nullptr; }

    UFUNCTION(BlueprintPure, Category="Exploration|Interaction")
    UTGWorldContextMenu* GetContextMenu() const { return ContextMenu; }

    UFUNCTION(BlueprintPure, Category="Exploration|Interaction")
    AActor* GetContextTarget() const { return ContextTarget.Get(); }

    UFUNCTION(BlueprintCallable, Category="Exploration|Interaction")
    void CloseContextMenu();

    /** Switch off to use the preserved native menu without changing assets or rebuilding. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Context Menu")
    bool bUseBlueprintContextMenu = true;

    UPROPERTY(BlueprintAssignable, Category="Exploration|Context Menu")
    FTGContextMenuRequested OnContextMenuRequested;

    /** Blueprint owns CreateWidget; this bridge applies the shared input/target lifetime rules. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Context Menu")
    bool ActivateContextMenu(AActor* Target, UTGWorldContextMenu* Widget, FVector2D ScreenPosition);

    void RetargetOrDismissContextMenu();

    UFUNCTION(BlueprintCallable, Category="Exploration|Context Menu")
    void ExecuteContextAction();

    UFUNCTION(BlueprintCallable, Category="Exploration|Context Menu")
    void ExecuteDialogueAction();

    /** A temporary camera owns only presentation; exploration view preferences stay untouched. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Dialogue Camera")
    bool BeginDialogueFocus(AActor* Speaker);
    UFUNCTION(BlueprintCallable, Category="Exploration|Dialogue Camera")
    void EndDialogueFocus(bool bImmediate = false);
    UFUNCTION(BlueprintPure, Category="Exploration|Dialogue Camera")
    ACameraActor* GetDialogueCamera() const { return DialogueCamera; }
    UFUNCTION(BlueprintPure, Category="Exploration|Dialogue Camera")
    TArray<FVector> GetDialogueCameraPath() const { return DialoguePath; }
    UPROPERTY(BlueprintReadOnly, Category="Exploration|Dialogue Camera") bool bDialogueCameraReturning = false;
    UPROPERTY(BlueprintReadOnly, Category="Exploration|Dialogue Camera") float DialogueCameraProgress = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="0.1",ClampMax="5")) float DialogueBlendDuration = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="0.1",ClampMax="5")) float DialogueReturnDuration = .7f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="4",ClampMax="40")) float DialogueProbeRadius = 12.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera") float DialogueFocusHeight = 110.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="100")) float DialogueThirdPersonDistance = 420.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="100")) float DialogueTopDownDistance = 700.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="20",ClampMax="100")) float DialogueFieldOfView = 60.f;
    /** Keep the speaker in the open region beside the left dialogue panel. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="0.55",ClampMax="0.9")) float DialogueScreenX = .76f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Dialogue Camera", meta=(ClampMin="0.2",ClampMax="0.8")) float DialogueScreenY = .45f;

    /** Finish this input lease before a different modal widget captures its own state. */
    void CloseContextMenuForExternalUI(UUserWidget* IncomingWidget = nullptr);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Interaction", meta=(ClampMin="1"))
    float RightMouseDragThreshold = 6.0f;

    /** Called with raw mouse delta while RMB is captured. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Camera")
    void RotateCamera(FVector2D MouseDelta);

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Camera")
    bool bTopDownCameraEnabled = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Camera")
    bool bOrbiting = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Camera")
    float DesiredArmLength = 1100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Zoom", meta=(ClampMin="100"))
    float MinArmLength = 400.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Zoom", meta=(ClampMin="100"))
    float MaxArmLength = 2200.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Zoom", meta=(ClampMin="1"))
    float ZoomStep = 120.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Zoom", meta=(ClampMin="0.1"))
    float ZoomInterpSpeed = 12.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Orbit", meta=(ClampMin="0.01"))
    float OrbitSensitivity = 0.25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Orbit")
    float MinPitch = -80.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Camera|Orbit")
    float MaxPitch = -25.0f;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    UPROPERTY(Transient) TObjectPtr<USpringArmComponent> CameraBoom;
    UPROPERTY() TObjectPtr<UMaterialInterface> EnemyOutlineMaterial;
    UPROPERTY(Transient) TObjectPtr<UPostProcessComponent> EnemyOutline;
    UPROPERTY(Transient) TObjectPtr<UTGWorldContextMenu> ContextMenu;
    TWeakObjectPtr<AActor> ContextTarget;
    FTGModalInputState ContextInput;
    FTimerHandle ContextRestoreTimer;
    bool bHasTopDownState = false;
    FRotator CachedTopDownRotation = FRotator(-60, 0, 0);
    FRotator CachedThirdPersonRotation = FRotator::ZeroRotator;
    float CachedThirdPersonArmLength = 230.0f;
    FVector2D CursorBeforeOrbit = FVector2D::ZeroVector;
    bool bRightMousePending = false;
    FVector2D RightMouseStart = FVector2D::ZeroVector;
    TWeakObjectPtr<AActor> PressedTarget;
    UPROPERTY(Transient) TObjectPtr<ACameraActor> DialogueCamera;
    UPROPERTY(Transient) FMinimalViewInfo DialogueLegStart;
    TWeakObjectPtr<AActor> DialogueViewTarget;
    TWeakObjectPtr<APawn> DialoguePawn;
    TWeakObjectPtr<AActor> DialogueSpeaker;
    TArray<FVector> DialoguePath;
    FVector DialogueDestination = FVector::ZeroVector;
    FVector DialogueLastSpeakerLocation = FVector::ZeroVector;
    float DialogueLegTime = 0.f;
    float DialogueLegDuration = 1.f;

    APlayerController* GetPlayerController() const;
    USpringArmComponent* FindCameraBoom();
    bool IsWorldUIBlocked() const;
    bool CanControlCamera(bool bRequireScenePointer) const;
    void StopOrbit(bool bRestoreInput);
    AActor* GetActorUnderCursor() const;
    void UpdateWorldHover();
    void ShowContextMenuForTarget(AActor* Target, FVector2D ScreenPosition);
    void OpenContextMenu(AActor* Target, FVector2D ScreenPosition);
    void HandleContextAction();
    void CloseContextMenuInternal(bool bExecuteAction, bool bImmediate, bool bDialogue = false);
    bool DialogueSegmentClear(FVector Start, FVector End, FHitResult* Hit = nullptr) const;
    bool BuildDialoguePath(FVector Start, FVector End, TArray<FVector>& OutPath) const;
    bool PlanDialogueFocus(FVector Start, TArray<FVector>& OutPath, FVector& OutDestination) const;
    FRotator DialogueLookRotation(FVector Location) const;
    void TickDialogueCamera(float DeltaTime);
    void ReleaseDialogueCamera(bool bRestoreView);
};
