#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Engine/EngineBaseTypes.h"
#include "TGHeroStateSubsystem.h"
#include "TGQuest.h"
#include "TGExplorationViewState.h"
#include "TGCampaignSave.generated.h"

/** Versioned value data only. No live actors, widgets, paths or battle snapshots. */
UCLASS(BlueprintType)
class THEGAME_API UTGCampaignSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 FormatVersion = 1;
    UPROPERTY(SaveGame) FDateTime SavedAt;
    UPROPERTY(SaveGame) FString MapPackage;
    UPROPERTY(SaveGame) FTransform PlayerTransform;
    UPROPERTY(SaveGame) FRotator ControlRotation;
    UPROPERTY(SaveGame) FTGExplorationViewState View;
    UPROPERTY(SaveGame) FTGHeroState Hero;
    UPROPERTY(SaveGame) TArray<FString> CollectedTreasures;
    UPROPERTY(SaveGame) TArray<FName> DefeatedEncounters;
    UPROPERTY(SaveGame) TArray<FTGQuestSavedEntry> Quests;
    UPROPERTY(SaveGame) TArray<FString> EncounterVictories;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGSaveSlotInfo
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName SlotId;
    UPROPERTY(BlueprintReadOnly) bool bExists = false;
    UPROPERTY(BlueprintReadOnly) bool bLoadable = false;
    UPROPERTY(BlueprintReadOnly) bool bRecoveredBackup = false;
    UPROPERTY(BlueprintReadOnly) FDateTime SavedAt;
    UPROPERTY(BlueprintReadOnly) FText Location;
    UPROPERTY(BlueprintReadOnly) FText Details;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTGSaveOperationFinished,bool,bSuccess,FText,Message);

UCLASS()
class THEGAME_API UTGCampaignSaveSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintCallable, Category="Campaign Save") bool SaveCampaign(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Campaign Save") bool LoadCampaign(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Campaign Save") bool ContinueLatest();
    UFUNCTION(BlueprintPure, Category="Campaign Save") FTGSaveSlotInfo GetSlotInfo(FName SlotId) const;
    UFUNCTION(BlueprintPure, Category="Campaign Save") TArray<FTGSaveSlotInfo> GetMenuSlots() const;
    UFUNCTION(BlueprintPure, Category="Campaign Save") bool CanSaveCampaign() const;
    UFUNCTION(BlueprintPure, Category="Campaign Save") FText GetSaveUnavailableReason() const;
    UFUNCTION(BlueprintPure, Category="Campaign Save") bool IsBusy() const { return PendingLoad!=nullptr; }
    UFUNCTION(BlueprintPure, Category="Campaign Save") FText GetLastMessage() const { return LastMessage; }
    UPROPERTY(BlueprintAssignable, Category="Campaign Save") FTGSaveOperationFinished OnOperationFinished;
    bool StartNewCampaign();
    static FName GetNewGameMap();
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return !IsTemplate() && PendingLoad!=nullptr; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
    static bool ValidSlotId(FName SlotId);
    static FString SlotPath(FName SlotId);
private:
    UPROPERTY(Transient) TObjectPtr<UTGCampaignSave> PendingLoad;
    UPROPERTY(Transient) TObjectPtr<UTGCampaignSave> PreviousCampaign;
    FText LastMessage;
    double LoadStarted=0;
    bool bLoadingFromDefeat=false;
    FDelegateHandle TravelFailureHandle;
    bool CheckWorldForSave(FText& Why) const;
    bool Capture(UTGCampaignSave* Data) const;
    bool Validate(const UTGCampaignSave* Data,FString& Why) const;
    UTGCampaignSave* ReadPath(const FString& Path) const;
    UTGCampaignSave* ReadSlot(FName Id,bool& bBackup) const;
    void ApplyData(const UTGCampaignSave* Data,bool bPrepareReturn);
    bool Finish(bool bSuccess,FText Message);
    void FailLoad();
    void HandleTravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Error);
};
