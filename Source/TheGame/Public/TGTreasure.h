#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "TGTreasure.generated.h"

class APlayerController;
class UStaticMeshComponent;
class UMaterialInterface;
class UTextBlock;
class UButton;

/** A hidden, non-colliding world point. Identity is stable within its map, never generated at runtime. */
UCLASS(Blueprintable)
class THEGAME_API ATGBuriedTreasure : public AActor
{
    GENERATED_BODY()
public:
    ATGBuriedTreasure();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treasure") FName TreasureId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treasure", meta=(ClampMin="1")) int64 GoldAmount = 250;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treasure") bool bEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treasure", meta=(ClampMin="1")) float DetectionRadius = 550.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treasure", meta=(ClampMin="1")) float DigRadius = 180.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treasure", meta=(ClampMin="0")) float MaxHeightDifference = 100.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Treasure|Appearance") TObjectPtr<UMaterialInterface> SignalMaterial;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Treasure|Appearance") TObjectPtr<UMaterialInterface> ExcavationMaterial;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Treasure|Appearance") TObjectPtr<UStaticMeshComponent> Signal;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Treasure|Appearance") TObjectPtr<UStaticMeshComponent> Excavation;
    UFUNCTION(BlueprintPure, Category="Treasure") bool IsCollected() const;
    UFUNCTION(BlueprintPure, Category="Treasure") bool IsIdentityUnique() const;
    UFUNCTION(BlueprintPure, Category="Treasure") bool CanBeDetectedBy(APlayerController* Player) const;
    UFUNCTION(BlueprintPure, Category="Treasure") bool CanBeDugBy(APlayerController* Player) const;
    UFUNCTION(BlueprintPure, Category="Treasure") FString GetTreasureKey() const;
    void UpdatePresentation(bool bDetected);
    /** Native transaction entry: HUD validates UI policy before opening the result modal. */
    bool TryCollect(APlayerController* Player);
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    bool bSignalVisible = false;
};

/** Appearance is supplied by WBP_TreasureFound, using the existing modal host and input lease. */
UCLASS(Abstract, Blueprintable)
class THEGAME_API UTGTreasureFoundWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Treasure") void SetGoldReward(int64 Gold);
    UPROPERTY(BlueprintReadOnly, Category="Treasure") int64 GoldReward = 0;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Reward;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UButton> Btn_Close;
};
