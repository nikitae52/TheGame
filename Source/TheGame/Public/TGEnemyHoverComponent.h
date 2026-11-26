#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "TGEnemyHoverComponent.generated.h"

class UMeshComponent;
class UCapsuleComponent;
class USphereComponent;
class APlayerController;
class UTGBattleScenario;

/** Marks an exploration enemy as a cursor target; preserves its original rendering state. */
UCLASS(ClassGroup=(Interaction), meta=(BlueprintSpawnableComponent))
class THEGAME_API UTGEnemyHoverComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    static constexpr int32 HoverStencil = 251;
    void SetHighlighted(bool bEnabled);
    USphereComponent* GetBattleTrigger() const;
    FName GetEncounterId() const;
    bool CanBeAttacked() const;
    UFUNCTION(BlueprintCallable, Category="Encounter")
    bool TryStartBattle(APlayerController* PlayerController);

    UPROPERTY(EditAnywhere, Category="Encounter")
    TObjectPtr<UTGBattleScenario> BattleScenario;

    UPROPERTY(BlueprintReadOnly, Category="Interaction") bool bHighlighted = false;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    // Low byte: stencil value. Bit 8: original custom-depth enabled state.
    UPROPERTY(Transient) TMap<TObjectPtr<UMeshComponent>, int32> PreviousDepthState;
    TWeakObjectPtr<UCapsuleComponent> CursorCapsule;
    ECollisionResponse PreviousVisibilityResponse = ECR_Ignore;
};
