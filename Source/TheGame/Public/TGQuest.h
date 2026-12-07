#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/Actor.h"
#include "QuestJournal/TGQuestJournalWidgets.h"
#include "TGQuest.generated.h"

class ATGInteractionNPC;

UENUM(BlueprintType)
enum class ETGQuestObjectiveType : uint8 { DefeatEncounter, CollectTreasure };
UENUM(BlueprintType)
enum class ETGQuestStatus : uint8 { Unavailable, Available, Active, ReadyToTurnIn, Completed };

/** Identity survives actor renames, movement, destruction and hard travel. */
USTRUCT(BlueprintType)
struct THEGAME_API FTGQuestTarget
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UWorld> Map;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName TargetId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Label;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGQuestObjective
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName ObjectiveId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Text;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ETGQuestObjectiveType Type = ETGQuestObjectiveType::DefeatEncounter;
    /** Every distinct target is required. Array length determines the goal count. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGQuestTarget> Targets;
};

UCLASS(BlueprintType)
class THEGAME_API UTGQuestDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest") FName QuestId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest") FText Title;
    /** Optional localized short title for notifications; journal/dialogue text stays independent. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest|Notifications") FText NotificationTitle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(MultiLine=true)) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest") bool bMainQuest = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest") bool bAutoStart = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(EditCondition="bAutoStart")) TSoftObjectPtr<UWorld> AutoStartMap;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest") bool bAutoComplete = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(ClampMin="0")) int64 GoldReward = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(MultiLine=true)) FText ExtraRewardText;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest") TArray<FTGQuestObjective> Objectives;
    UFUNCTION(BlueprintPure, Category="Quest") bool ValidateQuest(FString& Error) const;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGQuestProgress
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) ETGQuestStatus Status = ETGQuestStatus::Available;
    UPROPERTY(BlueprintReadOnly) TArray<int32> ObjectiveCounts;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTGQuestsChanged);

USTRUCT()
struct THEGAME_API FTGQuestSavedEntry
{
    GENERATED_BODY()
    UPROPERTY() TSoftObjectPtr<UTGQuestDefinition> Definition;
    UPROPERTY() FName QuestId;
    UPROPERTY() ETGQuestStatus Status = ETGQuestStatus::Available;
    UPROPERTY() FString DefinitionSignature;
};

UENUM(BlueprintType)
enum class ETGQuestNotificationKind : uint8 { ReadyToTurnIn, Completed };

/** Value-only queued message. Survives battle travel without retaining a widget or actor. */
USTRUCT(BlueprintType)
struct THEGAME_API FTGQuestNotification
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName QuestId;
    UPROPERTY(BlueprintReadOnly) FText Title;
    UPROPERTY(BlueprintReadOnly) ETGQuestNotificationKind Kind = ETGQuestNotificationKind::Completed;
    UPROPERTY(BlueprintReadOnly) int64 GoldReward = 0;
    UPROPERTY(BlueprintReadOnly) int32 CampaignGeneration = 0;
};

/** Session campaign state. Never stores a world actor or a widget. */
UCLASS()
class THEGAME_API UTGQuestSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintCallable, Category="Quest") bool RegisterQuest(UTGQuestDefinition* Quest);
    UFUNCTION(BlueprintPure, Category="Quest") ETGQuestStatus GetQuestStatus(FName QuestId) const;
    UFUNCTION(BlueprintPure, Category="Quest") FTGQuestProgress GetQuestProgress(FName QuestId) const;
    UFUNCTION(BlueprintPure, Category="Quest") UTGQuestDefinition* GetQuestDefinition(FName QuestId) const;
    UFUNCTION(BlueprintCallable, Category="Quest") bool TryAcceptQuest(FName QuestId, ATGInteractionNPC* Giver);
    UFUNCTION(BlueprintCallable, Category="Quest") bool TryTurnInQuest(FName QuestId, ATGInteractionNPC* Giver);
    UFUNCTION(BlueprintPure, Category="Quest") TArray<FQuestJournalEntryViewData> GetJournalEntries(bool bShowCompleted) const;
    UPROPERTY(BlueprintAssignable, Category="Quest") FTGQuestsChanged OnQuestsChanged;
    /** Trusted gameplay notification, only after the battle result has been committed. */
    void RecordEncounterVictory(FName Map, FName EncounterId);
    void RefreshProgress();
    static FString MapName(const TSoftObjectPtr<UWorld>& Map);
    static FString TargetKey(const FString& Map, FName Id);
    UFUNCTION(BlueprintPure, Category="Quest|Notifications") int32 GetPendingNotificationCount() const { return PendingNotifications.Num(); }
    UFUNCTION(BlueprintCallable, Category="Quest|Notifications") bool DequeueNotification(FTGQuestNotification& Notification);
    bool IsNotificationCurrent(const FTGQuestNotification& Notification) const;
    void RequeueNotification(const FTGQuestNotification& Notification);
    bool ExportCampaignState(TArray<FTGQuestSavedEntry>& Entries,TArray<FString>& Victories) const;
    static bool ValidateCampaignState(const TArray<FTGQuestSavedEntry>& Entries,const TArray<FString>& Victories,const TArray<FString>& Treasures,FString& Error);
    void ApplyValidatedCampaignState(const TArray<FTGQuestSavedEntry>& Entries,const TArray<FString>& Victories,const TArray<FString>& Treasures);
    void ClearCampaignState();
private:
    UPROPERTY(Transient) TMap<FName, TObjectPtr<UTGQuestDefinition>> Definitions;
    UPROPERTY(Transient) TMap<FName, FTGQuestProgress> Progress;
    UPROPERTY(Transient) TSet<FString> EncounterVictories;
    bool bMutating = false;
    UPROPERTY(Transient) TArray<FTGQuestNotification> PendingNotifications;
    int32 NotificationGeneration = 0;
    void QueueNotification(FName QuestId, ETGQuestNotificationKind Kind);
    bool HasTarget(ETGQuestObjectiveType Type, const FTGQuestTarget& Target) const;
    bool CanUseGiver(FName QuestId, ATGInteractionNPC* Giver) const;
    bool CompleteQuest(FName QuestId);
    void Reconcile();
    UFUNCTION() void HandleHeroChanged();
    UFUNCTION() void HandleCampaignReset();
};

/** Place on a map, assign the quest assets. Re-entering the map never resets progress. */
UCLASS(Blueprintable)
class THEGAME_API ATGQuestSetup : public AActor
{
    GENERATED_BODY()
public:
    ATGQuestSetup();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quests") TArray<TObjectPtr<UTGQuestDefinition>> Quests;
    UPROPERTY(EditAnywhere, Category="Quest Authoring") TObjectPtr<UTGQuestDefinition> EditQuest;
    UPROPERTY(EditAnywhere, Category="Quest Authoring", meta=(ClampMin="0")) int32 EditObjectiveIndex = 0;
    /** Pick actors with the Details eyedropper, then press Assign Targets. Editor use only. */
    UPROPERTY(EditAnywhere, Category="Quest Authoring") TArray<TSoftObjectPtr<AActor>> EditTargets;
    UPROPERTY(VisibleAnywhere, Category="Quest Authoring") FString AuthoringResult;
    UFUNCTION(CallInEditor, Category="Quest Authoring") void AssignTargets();
protected:
    virtual void BeginPlay() override;
};
