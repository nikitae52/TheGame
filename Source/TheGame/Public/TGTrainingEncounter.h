#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TGTrainingEncounter.generated.h"

class USphereComponent;
class UTGEnemyHoverComponent;
class UWidgetComponent;
class STextBlock;

/** Stationary practice opponent that introduces the exploration battle controls. */
UCLASS()
class THEGAME_API ATGTrainingEncounter : public ACharacter
{
    GENERATED_BODY()

public:
    ATGTrainingEncounter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(EditAnywhere, Category="Encounter")
    FName EncounterId = TEXT("MT_Training");

    UPROPERTY(VisibleAnywhere, Category="Encounter")
    TObjectPtr<USphereComponent> BattleTrigger;

    UPROPERTY(VisibleAnywhere, Category="Encounter")
    TObjectPtr<UTGEnemyHoverComponent> EnemyTarget;

    UPROPERTY(VisibleAnywhere, Category="Encounter")
    TObjectPtr<UWidgetComponent> Hint;

    TSharedPtr<STextBlock> HintInstructions;
    TSharedPtr<STextBlock> HintRecruitment;

    UFUNCTION()
    void OnBattleOverlap(UPrimitiveComponent* Component, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);
};
