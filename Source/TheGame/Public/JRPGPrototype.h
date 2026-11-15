#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "Blueprint/UserWidget.h"
#include "TGGameMode.h"
#include "TGExplorationViewState.h"
#include "JRPGPrototype.generated.h"

class UButton;
class USphereComponent;
class USkeletalMeshComponent;
class UTextRenderComponent;

/** Session state survives the hard travel between exploration and the tactical map. */
UCLASS()
class THEGAME_API UJRPGPrototypeGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;

    UFUNCTION(BlueprintCallable, Category="Prototype")
    bool BeginEncounter(FName EncounterId, AActor* Traveller);

    UFUNCTION(BlueprintCallable, Category="Prototype")
    void AutoVictory();

    UFUNCTION(BlueprintCallable, Category="Prototype")
    void ResetEncounter();

    void ExplorationReady(bool bShowExplorationOverlay = true);
    void BattleReady();
    UFUNCTION(BlueprintPure, Category="Prototype")
    bool IsDefeated(FName Id) const { return DefeatedEncounters.Contains(Id); }
    bool IsInBattle() const { return bInBattle; }
    int32 GetVictoryCount() const { return VictoryCount; }

private:
    void ShowOverlay(bool Battle);
    void RemoveOverlay();
    void Travel(FName Map);
    bool SmokeTick(float DeltaSeconds);
    void FinishSmokeTest(bool Passed, const FString& Detail);

    UPROPERTY(Transient) TObjectPtr<class UJRPGPrototypeWidget> Overlay;
    UPROPERTY(Transient) TSet<FName> DefeatedEncounters;
    UPROPERTY(Transient) FName ActiveEncounter;
    UPROPERTY(Transient) FName ReturnMap;
    FTransform ReturnTransform;
    FRotator ReturnCamera;
    UPROPERTY(Transient) FTGExplorationViewState ReturnExplorationView;
    bool bHasReturn = false;
    bool bInBattle = false;
    bool bTransitioning = false;
    int32 VictoryCount = 0;
    FTSTicker::FDelegateHandle SmokeTicker;
    double SmokeStart = 0;
    double SmokeStageStart = 0;
    double LastSmokeLog = 0;
    int32 SmokeStage = 0;
    bool bSmokeFinished = false;
    TSet<FString> SmokeCaptures;
};

UCLASS()
class THEGAME_API AJRPGExplorationGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, Category="Prototype")
    bool bShowExplorationOverlay = true;
};

/** Retains the original tactical controller and RTS camera. */
UCLASS()
class THEGAME_API AJRPGPrototypeBattleGameMode : public ATGGameMode
{
    GENERATED_BODY()
public:
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void BeginPlay() override;
};

UCLASS()
class THEGAME_API AJRPGWorldEnemy : public AActor
{
    GENERATED_BODY()
public:
    AJRPGWorldEnemy();
    virtual void BeginPlay() override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter")
    FName EncounterId = TEXT("TrainingGuard");
private:
    UFUNCTION() void HandleOverlap(AActor* OverlappedActor, AActor* OtherActor);
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Trigger;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Appearance;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
};

UCLASS()
class THEGAME_API UJRPGPrototypeWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    bool bBattle = false;
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    void ClickVictoryForTest();
private:
    UFUNCTION() void HandleVictory();
    UFUNCTION() void HandleReset();
    UPROPERTY(Transient) TObjectPtr<UButton> VictoryButton;
};
