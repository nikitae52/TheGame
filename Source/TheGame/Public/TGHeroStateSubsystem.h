#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Battle/TGBattleScenario.h"
#include "TGHeroStateSubsystem.generated.h"

class UDataTable;
struct FUnitDataRow;
class ATGRecruiter;
class APlayerController;

/** One stack per unit type. Deployment positions belong to the battle request, not the world army. */
USTRUCT(BlueprintType)
struct THEGAME_API FTGHeroArmyStack
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SquadId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName UnitId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Count = 0;
    /** 0 means full health, as in FTGBattleSquad. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 WoundedUnitHealth = 0;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGHeroState
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int64 Gold = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Leadership = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGHeroArmyStack> Army;
};

UENUM(BlueprintType)
enum class ETGHeroStateResult : uint8
{
    Success,
    InvalidAmount,
    InsufficientGold,
    GoldOverflow,
    UnknownUnit,
    InvalidUnitData,
    NotEnoughLeadership,
    ArmyFull,
    SquadNotFound,
    NotEnoughUnits,
    InvalidLeadership,
    InvalidRecruiter,
    NotForSale,
    InvalidOffer,
    GameplayBlocked
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGRecruitmentQuote
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName UnitId;
    UPROPERTY(BlueprintReadOnly) int64 UnitPrice = 0;
    UPROPERTY(BlueprintReadOnly) int32 OwnedCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 Capacity = 0;
    UPROPERTY(BlueprintReadOnly) int32 MaxRecruitable = 0;
    UPROPERTY(BlueprintReadOnly) ETGHeroStateResult Result = ETGHeroStateResult::InvalidRecruiter;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTGHeroStateChanged);

/** Single-player campaign data. Survives hard level travel; owns no world actors or UI. */
UCLASS(Config=Game)
class THEGAME_API UTGHeroStateSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintPure, Category="Hero State") FTGHeroState GetState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Hero State") int64 GetGold() const { return State.Gold; }
    UFUNCTION(BlueprintPure, Category="Hero State") int32 GetLeadership() const { return State.Leadership; }
    UFUNCTION(BlueprintPure, Category="Hero State") TArray<FTGHeroArmyStack> GetArmy() const { return State.Army; }
    UFUNCTION(BlueprintPure, Category="Hero State") int32 GetMaxArmySlots() const { return MaxArmySlots; }
    UFUNCTION(BlueprintPure, Category="Hero State") int32 GetUnitCount(FName UnitId) const;
    /** floor(hero leadership / unit leadership), independently for each type. */
    UFUNCTION(BlueprintPure, Category="Hero State") int32 GetUnitCapacity(FName UnitId) const;
    UFUNCTION(BlueprintPure, Category="Hero State") int32 GetFreeUnitCapacity(FName UnitId) const;

    /** Low-level state operations; use TryRecruit for a purchase. */
    UFUNCTION(BlueprintCallable, Category="Hero State") ETGHeroStateResult TryChangeGold(int64 Delta);
    UFUNCTION(BlueprintCallable, Category="Hero State") ETGHeroStateResult TrySetLeadership(int32 Leadership);
    UFUNCTION(BlueprintCallable, Category="Hero State") ETGHeroStateResult TryAddUnits(FName UnitId, int32 Count);
    UFUNCTION(BlueprintCallable, Category="Hero State") ETGHeroStateResult TryRemoveUnits(FName UnitId, int32 Count);
    UFUNCTION(BlueprintPure, Category="Recruitment")
    FTGRecruitmentQuote GetRecruitmentQuote(APlayerController* Buyer, ATGRecruiter* Recruiter, FName UnitId) const;
    /** Revalidates the live offer and interaction; gold and army change together with one notification. */
    UFUNCTION(BlueprintCallable, Category="Recruitment")
    ETGHeroStateResult TryRecruit(APlayerController* Buyer, ATGRecruiter* Recruiter, FName UnitId, int32 Count);
    UFUNCTION(BlueprintPure, Category="Hero State|Battle") TArray<FTGBattleSquad> BuildBattleArmy() const;
    UFUNCTION(BlueprintPure, Category="Hero State|Battle") bool IsArmyBattleLocked() const { return !BattleEncounter.IsNone(); }
    /** Called only after a request has successfully queued, before leaving the exploration world. */
    bool LockArmyForBattle(FName EncounterId);
    void CancelBattleSnapshot();
    /** Validates the complete allied result set before changing any campaign data. Consumed once. */
    UFUNCTION(BlueprintCallable, Category="Hero State|Battle")
    bool ApplyBattleResults(FName EncounterId,const TArray<FTGBattleSquadResult>& Results,TArray<FString>& Errors);
    /** Explicit new-game operation; never called when entering a map or resetting an encounter. */
    UFUNCTION(BlueprintCallable, Category="Hero State") void ResetToInitialState();
    UPROPERTY(BlueprintAssignable, Category="Hero State") FTGHeroStateChanged OnHeroStateChanged;
    UPROPERTY(BlueprintAssignable, Category="Hero State") FTGHeroStateChanged OnCampaignReset;

    UFUNCTION(BlueprintPure, Category="Hero State|Treasure")
    bool HasCollectedTreasure(const FString& Key) const { return !Key.IsEmpty() && CollectedTreasures.Contains(Key); }
    /** Gold and identity are committed together before notifying UI / gameplay observers. */
    bool TryCollectTreasure(const FString& Key, int64 Gold);
    void ExportCampaignState(FTGHeroState& Hero, TArray<FString>& Treasures) const;
    bool ValidateCampaignState(const FTGHeroState& Hero, const TArray<FString>& Treasures, FString& Error) const;
    void ApplyValidatedCampaignState(const FTGHeroState& Hero, const TArray<FString>& Treasures);

    const FUnitDataRow* FindUnitData(FName UnitId) const;

private:
    UPROPERTY(Transient) FTGHeroState State;
    UPROPERTY(Transient) TSet<FString> CollectedTreasures;
    UPROPERTY(Transient) TObjectPtr<UDataTable> UnitTable;
    UPROPERTY(Transient) FName BattleEncounter;
    UPROPERTY(Transient) TArray<FTGHeroArmyStack> BattleArmy;
    UPROPERTY(Config) int64 InitialGold = 0;
    UPROPERTY(Config) int32 InitialLeadership = 0;
    /** Current HUD has three cards. More types require a presentation change first. */
    UPROPERTY(Config) int32 MaxArmySlots = 3;
    int32 FindStack(FName UnitId) const;
    int32 CapacityAtLeadership(const FUnitDataRow& Row,int32 Leadership) const;
    ETGHeroStateResult ValidateAddUnits(FName UnitId,int32 Count) const;
    void ApplyAddUnits(FName UnitId,int32 Count);
};

UCLASS()
class THEGAME_API UTGHeroStateLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="Hero State", meta=(WorldContext="WorldContextObject"))
    static UTGHeroStateSubsystem* GetHeroState(const UObject* WorldContextObject);
};
