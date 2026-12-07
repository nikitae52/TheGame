#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMeshActor.h"
#include "TGGuardedCrystal.generated.h"

class ALight;
class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UWidgetComponent;

DECLARE_MULTICAST_DELEGATE(FTGCrystalShattered);

/** Exploration landmark that shares its guardian's saved victory state. */
UCLASS(Blueprintable)
class THEGAME_API ATGGuardedCrystal : public AStaticMeshActor
{
    GENERATED_BODY()
public:
    ATGGuardedCrystal();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crystal") FName GuardianId;
    UPROPERTY(EditInstanceOnly, Category="Crystal") TObjectPtr<ALight> GlowLight;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UStaticMeshComponent> Rubble;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CrystalGrowths;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CrystalGrowthRubble;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UWidgetComponent> Hint;
    UPROPERTY(EditAnywhere, Category="Crystal") TObjectPtr<UStaticMesh> FragmentMesh;
    UPROPERTY(EditAnywhere, Category="Crystal", meta=(ClampMin="0")) float HintDistance=2000.f;
    UPROPERTY(BlueprintReadOnly, Transient, Category="Crystal") bool bShattered=false;
    bool IsClearedOnMap() const;
    FTGCrystalShattered OnShattered;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    void Shatter(bool bAnimate);
    void LaunchGrowthChips();
    void UpdateGrowthChips(float Time);
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Fragments;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> GrowthChips;
    TArray<FTransform> GrowthChipLaunches;
    float BreakTime=0.f;
    bool bAwaitingBreak=false;
};
