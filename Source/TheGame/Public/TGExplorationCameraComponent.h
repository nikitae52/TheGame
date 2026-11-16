#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGExplorationViewState.h"
#include "TGExplorationCameraComponent.generated.h"

class APlayerController;
class USpringArmComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTGExplorationViewRestored, const FTGExplorationViewState&, ViewState);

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
    bool bHasTopDownState = false;
    FRotator CachedTopDownRotation = FRotator(-60, 0, 0);
    FRotator CachedThirdPersonRotation = FRotator::ZeroRotator;
    float CachedThirdPersonArmLength = 230.0f;
    FVector2D CursorBeforeOrbit = FVector2D::ZeroVector;

    APlayerController* GetPlayerController() const;
    USpringArmComponent* FindCameraBoom();
    bool IsWorldUIBlocked() const;
    bool CanControlCamera(bool bRequireScenePointer) const;
    void StopOrbit(bool bRestoreInput);
};
