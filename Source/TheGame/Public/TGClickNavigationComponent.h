#pragma once

#include "CoreMinimal.h"
#include "AITypes.h"
#include "Components/ActorComponent.h"
#include "TGClickNavigationComponent.generated.h"

class APlayerController;
class AController;
class AStaticMeshActor;
class UMaterialInterface;
class UPathFollowingComponent;
class UStaticMesh;
class ATGRecruiter;
class ATGInteractionNPC;
struct FPathFollowingResult;

UENUM(BlueprintType)
enum class ETGClickMoveResult : uint8
{
    Accepted,
    Disabled,
    UIBlocked,
    NoSurface,
    UnwalkableSurface,
    OffNavigation,
    Unreachable,
    MovementUnavailable
};

/** Complete-path navigation for the existing exploration PlayerController. */
UCLASS(ClassGroup=(Navigation), meta=(BlueprintSpawnableComponent))
class THEGAME_API UTGClickNavigationComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTGClickNavigationComponent();

    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    void SetNavigationEnabled(bool bEnabled);

    /** Modal UI stops the current route and rejects new world commands. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    void SetUIBlocked(bool bBlocked);

    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    ETGClickMoveResult TryMoveToCursor();

    /** Same validation used by cursor commands; also useful for scripted destinations. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    ETGClickMoveResult TryMoveToLocation(FVector WorldLocation);

    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    ETGClickMoveResult TryMoveToLocationWithPace(FVector WorldLocation, bool bWalk);

    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    void CancelClickMovement();

    /** Space: cancel the route and any interaction queued at its end. Top-down only. */
    UFUNCTION(BlueprintCallable, Category="Exploration|Navigation")
    void StopCurrentAction();

    UFUNCTION(BlueprintCallable, Category="Exploration|Interaction")
    bool TryInteractWithRecruiter(ATGRecruiter* Recruiter);

    UFUNCTION(BlueprintCallable, Category="Exploration|Dialogue")
    bool TryTalkToRecruiter(ATGRecruiter* Recruiter);
    UFUNCTION(BlueprintCallable, Category="Exploration|Dialogue") bool TryTalkToNPC(ATGInteractionNPC* NPC);
    UPROPERTY(BlueprintReadOnly, Category="Exploration|Dialogue") TWeakObjectPtr<ATGInteractionNPC> PendingDialogueNPC;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Interaction")
    TWeakObjectPtr<ATGRecruiter> PendingRecruiter;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Dialogue")
    bool bPendingRecruiterDialogue = false;

    UFUNCTION(BlueprintCallable, Category="Exploration|Interaction")
    bool TryAttackEnemy(AActor* Enemy);

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Interaction")
    TWeakObjectPtr<AActor> PendingEnemy;

    /** Gate locomotion input without disabling acceleration-based path following. */
    UFUNCTION(BlueprintPure, Category="Exploration|Navigation")
    static bool IsManualMovementAllowed(AController* Controller);

    /** Preserve the character's normal speed policy outside click navigation. */
    UFUNCTION(BlueprintPure, Category="Exploration|Navigation")
    static float ResolveMovementSpeed(AController* Controller, float ManualSpeed);

    static bool IsPointerOverScene(APlayerController* PlayerController);

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Navigation")
    bool bWalkToDestination = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Navigation|Pace", meta=(ClampMin="1"))
    float RunSpeed = 250.1523f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Navigation|Pace", meta=(ClampMin="1"))
    float WalkSpeed = 94.515f;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Navigation")
    bool bNavigationEnabled = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Navigation")
    bool bUIBlocked = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Navigation")
    bool bHasActiveMove = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Navigation")
    FVector CurrentDestination = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|Navigation")
    ETGClickMoveResult LastResult = ETGClickMoveResult::Disabled;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Navigation", meta=(ClampMin="1"))
    float AcceptanceRadius = 35.0f;

    /** Small projection prevents a click on one surface snapping to a distant floor. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Navigation")
    FVector ProjectionExtent = FVector(30.0, 30.0, 80.0);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Navigation|Marker")
    TObjectPtr<UMaterialInterface> AcceptedMarkerMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Exploration|Navigation|Marker")
    TObjectPtr<UMaterialInterface> RejectedMarkerMaterial;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    UPROPERTY(Transient) TObjectPtr<UPathFollowingComponent> PathFollowing;
    UPROPERTY(Transient) TObjectPtr<AStaticMeshActor> DestinationMarker;
    UPROPERTY(Transient) TObjectPtr<AStaticMeshActor> RejectionMarker;
    UPROPERTY() TObjectPtr<UStaticMesh> MarkerMesh;

    FAIRequestID ActiveRequest = FAIRequestID::InvalidRequest;
    double RejectionExpiry = 0.0;
    double NextAttackRepathTime = 0.0;
    FVector LastAttackTargetLocation = FVector::ZeroVector;

    APlayerController* GetPlayerController() const;
    bool EnsurePathFollowing();
    bool TryApproachRecruiter(ATGInteractionNPC* Recruiter, bool bDialogue);
    bool IsPointerOverGameViewport() const;
    bool IsWorldInputBlocked() const;
    ETGClickMoveResult Reject(ETGClickMoveResult Reason, const FVector* Location = nullptr);
    void ShowMarker(TObjectPtr<AStaticMeshActor>& Marker, const FVector& Location, UMaterialInterface* Material);
    void HandleMoveFinished(FAIRequestID RequestID, const FPathFollowingResult& Result);
};
