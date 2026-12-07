#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "Blueprint/UserWidget.h"
#include "TGGameMode.h"
#include "TGExplorationViewState.h"
#include "Battle/TGBattleScenario.h"
#include "JRPGPrototype.generated.h"

class UButton;
class USphereComponent;
class USkeletalMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class ETGCampaignBattleOutcome : uint8 { None, Victory, Defeat, PreparationFailed };

/** Session state survives the hard travel between exploration and the tactical map. */
UCLASS(Config=Game)
class THEGAME_API UJRPGPrototypeGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;

    UFUNCTION(BlueprintCallable, Category="Prototype")
    bool BeginEncounter(FName EncounterId, AActor* Traveller);
    UFUNCTION(BlueprintCallable, Category="Prototype")
    bool BeginEncounterWithScenario(FName EncounterId,AActor* Traveller,UTGBattleScenario* Scenario);
    /** Called by the real unit-death path; determines the outcome from managed squads. */
    void CheckBattleOutcome();
    bool IsCampaignBattle() const { return bCampaignBattle; }
    UPROPERTY(BlueprintReadOnly, Category="Prototype") ETGCampaignBattleOutcome LastBattleOutcome = ETGCampaignBattleOutcome::None;
    UPROPERTY(BlueprintReadOnly, Category="Prototype") FString LastEncounterError;

    UFUNCTION(BlueprintCallable, Category="Prototype")
    void AutoVictory();

    UFUNCTION(BlueprintCallable, Category="Prototype")
    void ResetEncounter();

    void ExplorationReady(bool bShowExplorationOverlay = true);
    void BattleReady();
    UFUNCTION(BlueprintPure, Category="Prototype")
    bool IsDefeated(FName Id) const { return DefeatedEncounters.Contains(Id); }
    bool IsInBattle() const { return bInBattle; }
    bool HasCampaignDefeat() const { return bInBattle && LastBattleOutcome==ETGCampaignBattleOutcome::Defeat; }
    void ShowCampaignDefeat();
    int32 GetVictoryCount() const { return VictoryCount; }
    TArray<FName> GetDefeatedEncounters() const { return DefeatedEncounters.Array(); }
    void PrepareSavedCampaign(const TArray<FName>& Defeated,FName Map,const FTransform& Transform,const FRotator& Rotation,const FTGExplorationViewState& View);
    void ClearCampaignSession(const TArray<FName>& Defeated = {});
    bool HasPendingReturn() const { return bHasReturn; }
    bool ConsumeCrystalBreak(FName Guardian);

private:
    void ShowOverlay(bool Battle);
    void RemoveOverlay();
    void Travel(FName Map,bool bBattleTravel=false);
    bool RejectEncounter(const FString& Error);
    void FinishCampaignBattle(bool bVictory,const TArray<FTGBattleSquadResult>& Results);
    void AbortCampaignBattle(const FString& Error);
    void FreezeBattle();
    UFUNCTION() void HandleBattlePrepared(bool bSucceeded,const TArray<FString>& Errors);
    bool SmokeTick(float DeltaSeconds);
    void FinishSmokeTest(bool Passed, const FString& Detail);

    UPROPERTY(Transient) TObjectPtr<class UJRPGPrototypeWidget> Overlay;
    UPROPERTY(Transient) TSet<FName> DefeatedEncounters;
    UPROPERTY(Transient) FName ActiveEncounter;
    FName PendingCrystalBreak;
    UPROPERTY(Transient) FName ReturnMap;
    FTransform ReturnTransform;
    FRotator ReturnCamera;
    UPROPERTY(Transient) FTGExplorationViewState ReturnExplorationView;
    UPROPERTY(Config) TSoftObjectPtr<UTGBattleScenario> DefaultBattleScenario = TSoftObjectPtr<UTGBattleScenario>(FSoftObjectPath(TEXT("/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic.DA_BattleDemo_Automatic")));
    bool bCampaignBattle = false;
    double EncounterBlockedUntil = 0.0;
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
    static TSubclassOf<APlayerController> ResolveBattleControllerClass();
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
