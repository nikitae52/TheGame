#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGInteractionNPC.generated.h"

class UTGDialogueAsset;
class UTGDialogueWidget;
class UTGQuestDefinition;
class USphereComponent;
class UMeshComponent;
class UMaterialInterface;
class APawn;

/** Shared interaction contract. Trading is an optional feature of the recruiter subclass. */
UCLASS(Blueprintable)
class THEGAME_API ATGInteractionNPC : public AActor
{
    GENERATED_BODY()
public:
    ATGInteractionNPC();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue") TObjectPtr<UTGDialogueAsset> Dialogue;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dialogue") TSubclassOf<UTGDialogueWidget> DialogueWidgetClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quests") TArray<TObjectPtr<UTGQuestDefinition>> QuestOffers;
    UPROPERTY(EditDefaultsOnly, Category="Interaction") TObjectPtr<UMaterialInterface> HoverMaterial;
    void SetInteractionHighlighted(bool bHighlighted);
    USphereComponent* GetInteractionZone() const;
    UFUNCTION(BlueprintPure, Category="Interaction") bool IsInInteractionRange(APawn* Pawn) const;
    UFUNCTION(BlueprintCallable, Category="Interaction") bool TryKeyboardDialogue(APlayerController* Player);
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(Transient) TMap<TObjectPtr<UMeshComponent>, TObjectPtr<UMaterialInterface>> PreviousOverlays;
};

/** Starter villager presentation. Its child Blueprint owns editable mesh, materials and dialogue. */
UCLASS(Blueprintable)
class THEGAME_API ATGQuestVillager : public ATGInteractionNPC
{
    GENERATED_BODY()
public:
    ATGQuestVillager();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UCapsuleComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USphereComponent> InterractionZone;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USkeletalMeshComponent> VillagerMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UWidgetComponent> InterractionPromt;
protected:
    virtual void BeginPlay() override;
};
