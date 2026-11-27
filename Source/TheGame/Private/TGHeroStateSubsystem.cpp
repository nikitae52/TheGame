#include "TGHeroStateSubsystem.h"

#include "TGUnit.h"
#include "TGRecruiter.h"
#include "JRPGPrototype.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UTGHeroStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UnitTable=LoadObject<UDataTable>(nullptr,TEXT("/Game/DT_HumanUnits"));
    // The three-card presentation is the current supported campaign army size.
    MaxArmySlots=FMath::Clamp(MaxArmySlots,1,3);
    ResetToInitialState();
}

void UTGHeroStateSubsystem::ResetToInitialState()
{
    if(IsArmyBattleLocked())return;
    State=FTGHeroState();
    CollectedTreasures.Reset();
    State.Gold=FMath::Max(int64(0),InitialGold);
    State.Leadership=FMath::Max(0,InitialLeadership);
    const FName StarterUnit(TEXT("Human_Peasant"));
    if(ValidateAddUnits(StarterUnit,1)==ETGHeroStateResult::Success)
        ApplyAddUnits(StarterUnit,1);
    OnCampaignReset.Broadcast();
    OnHeroStateChanged.Broadcast();
}

const FUnitDataRow* UTGHeroStateSubsystem::FindUnitData(FName UnitId) const
{
    return !UnitId.IsNone()&&UnitTable&&UnitTable->GetRowStruct()==FUnitDataRow::StaticStruct()
        ?UnitTable->FindRow<FUnitDataRow>(UnitId,TEXT("Hero army"),false):nullptr;
}

int32 UTGHeroStateSubsystem::FindStack(FName UnitId) const
{
    return State.Army.IndexOfByPredicate([UnitId](const FTGHeroArmyStack& Stack){return Stack.UnitId==UnitId;});
}

int32 UTGHeroStateSubsystem::GetUnitCount(FName UnitId) const
{
    const int32 Index=FindStack(UnitId);return Index==INDEX_NONE?0:State.Army[Index].Count;
}

int32 UTGHeroStateSubsystem::CapacityAtLeadership(const FUnitDataRow& Row,int32 Leadership) const
{
    if(Row.Leadership<=0||Row.MaxHealth<=0)return 0;
    // Match the battle constructor's int32 total-health bound as well.
    return FMath::Min(Leadership/Row.Leadership,MAX_int32/Row.MaxHealth);
}

int32 UTGHeroStateSubsystem::GetUnitCapacity(FName UnitId) const
{
    const auto* Row=FindUnitData(UnitId);return Row?CapacityAtLeadership(*Row,State.Leadership):0;
}

int32 UTGHeroStateSubsystem::GetFreeUnitCapacity(FName UnitId) const
{
    if(FindStack(UnitId)==INDEX_NONE&&State.Army.Num()>=MaxArmySlots)return 0;
    return FMath::Max(0,GetUnitCapacity(UnitId)-GetUnitCount(UnitId));
}

ETGHeroStateResult UTGHeroStateSubsystem::TryChangeGold(int64 Delta)
{
    if(IsArmyBattleLocked())return ETGHeroStateResult::GameplayBlocked;
    // Compare against -Gold, never negate the requested delta (which may be MIN_int64).
    if(Delta<0&&Delta < -State.Gold)return ETGHeroStateResult::InsufficientGold;
    if(Delta>0&&State.Gold>MAX_int64-Delta)return ETGHeroStateResult::GoldOverflow;
    if(Delta!=0){State.Gold+=Delta;OnHeroStateChanged.Broadcast();}
    return ETGHeroStateResult::Success;
}

bool UTGHeroStateSubsystem::TryCollectTreasure(const FString& Key, int64 GoldReward)
{
    if (Key.IsEmpty() || GoldReward <= 0 || IsArmyBattleLocked() || CollectedTreasures.Contains(Key)
        || State.Gold > MAX_int64-GoldReward) return false;
    CollectedTreasures.Add(Key);
    State.Gold += GoldReward;
    OnHeroStateChanged.Broadcast();
    return true;
}

ETGHeroStateResult UTGHeroStateSubsystem::TrySetLeadership(int32 Leadership)
{
    if(IsArmyBattleLocked())return ETGHeroStateResult::GameplayBlocked;
    if(Leadership<0)return ETGHeroStateResult::InvalidLeadership;
    // Do not silently discard soldiers if a caller tries to lower the capacity.
    for(const auto& Stack:State.Army)
    {
        const auto* Row=FindUnitData(Stack.UnitId);
        if(!Row||Stack.Count>CapacityAtLeadership(*Row,Leadership))return ETGHeroStateResult::NotEnoughLeadership;
    }
    if(State.Leadership!=Leadership){State.Leadership=Leadership;OnHeroStateChanged.Broadcast();}
    return ETGHeroStateResult::Success;
}

ETGHeroStateResult UTGHeroStateSubsystem::TryAddUnits(FName UnitId,int32 Count)
{
    const auto Result=ValidateAddUnits(UnitId,Count);
    if(Result!=ETGHeroStateResult::Success)return Result;
    ApplyAddUnits(UnitId,Count);
    OnHeroStateChanged.Broadcast();return ETGHeroStateResult::Success;
}

ETGHeroStateResult UTGHeroStateSubsystem::ValidateAddUnits(FName UnitId,int32 Count) const
{
    if(IsArmyBattleLocked())return ETGHeroStateResult::GameplayBlocked;
    if(Count<=0)return ETGHeroStateResult::InvalidAmount;
    const auto* Row=FindUnitData(UnitId);
    if(!Row)return ETGHeroStateResult::UnknownUnit;
    if(Row->Leadership<=0||Row->MaxHealth<=0)return ETGHeroStateResult::InvalidUnitData;
    const int32 Index=FindStack(UnitId);
    if(Index==INDEX_NONE&&State.Army.Num()>=MaxArmySlots)return ETGHeroStateResult::ArmyFull;
    const int64 Total=int64(GetUnitCount(UnitId))+Count;
    if(Total>GetUnitCapacity(UnitId))return ETGHeroStateResult::NotEnoughLeadership;
    return ETGHeroStateResult::Success;
}

void UTGHeroStateSubsystem::ApplyAddUnits(FName UnitId,int32 Count)
{
    const int32 Index=FindStack(UnitId);
    if(Index!=INDEX_NONE)State.Army[Index].Count+=Count;
    else
    {
        FTGHeroArmyStack Stack;
        Stack.SquadId=FName(*(TEXT("Hero_")+FGuid::NewGuid().ToString(EGuidFormats::Digits)));
        Stack.UnitId=UnitId;Stack.Count=Count;
        State.Army.Add(Stack);
    }
}

FTGRecruitmentQuote UTGHeroStateSubsystem::GetRecruitmentQuote(APlayerController* Buyer,ATGRecruiter* Recruiter,FName UnitId) const
{
    FTGRecruitmentQuote Quote;Quote.UnitId=UnitId;
    Quote.OwnedCount=GetUnitCount(UnitId);Quote.Capacity=GetUnitCapacity(UnitId);
    if(IsArmyBattleLocked()){Quote.Result=ETGHeroStateResult::GameplayBlocked;return Quote;}
    if(!IsValid(Buyer)||!Buyer->IsLocalController()||Buyer->GetGameInstance()!=GetGameInstance()
        ||!IsValid(Recruiter)||!Recruiter->bTradingEnabled||Recruiter->GetWorld()!=Buyer->GetWorld()
        ||!Buyer->GetPawn()||!Recruiter->IsOverlappingActor(Buyer->GetPawn()))return Quote;
    if(const auto* GI=Cast<UJRPGPrototypeGameInstance>(GetGameInstance());GI&&GI->IsInBattle())
    {Quote.Result=ETGHeroStateResult::GameplayBlocked;return Quote;}
    if(Recruiter->Offers.IsEmpty()||Recruiter->Offers.Num()>3)
    {Quote.Result=ETGHeroStateResult::InvalidOffer;return Quote;}
    TSet<FName> Types;const FTGRecruitmentOffer* Match=nullptr;
    for(const auto& Offer:Recruiter->Offers)
    {
        if(Offer.UnitId.IsNone()||Types.Contains(Offer.UnitId)||Offer.UnitPrice<=0)
        {Quote.Result=ETGHeroStateResult::InvalidOffer;return Quote;}
        Types.Add(Offer.UnitId);if(Offer.UnitId==UnitId)Match=&Offer;
    }
    if(!Match){Quote.Result=ETGHeroStateResult::NotForSale;return Quote;}
    Quote.UnitPrice=Match->UnitPrice;
    Quote.Result=ValidateAddUnits(UnitId,1);
    if(Quote.Result!=ETGHeroStateResult::Success)return Quote;
    const int64 Affordable=State.Gold/Quote.UnitPrice;
    Quote.MaxRecruitable=int32(FMath::Min(int64(GetFreeUnitCapacity(UnitId)),Affordable));
    if(Quote.MaxRecruitable<=0)Quote.Result=ETGHeroStateResult::InsufficientGold;
    return Quote;
}

ETGHeroStateResult UTGHeroStateSubsystem::TryRecruit(APlayerController* Buyer,ATGRecruiter* Recruiter,FName UnitId,int32 Count)
{
    if(Count<=0)return ETGHeroStateResult::InvalidAmount;
    const auto Quote=GetRecruitmentQuote(Buyer,Recruiter,UnitId);
    if(Quote.Result!=ETGHeroStateResult::Success)return Quote.Result;
    const auto Result=ValidateAddUnits(UnitId,Count);
    if(Result!=ETGHeroStateResult::Success)return Result;
    // Division before multiplication prevents overflow, including a maliciously large request.
    if(int64(Count)>State.Gold/Quote.UnitPrice)return ETGHeroStateResult::InsufficientGold;
    const int64 Cost=Quote.UnitPrice*Count;
    ApplyAddUnits(UnitId,Count);
    State.Gold-=Cost;
    OnHeroStateChanged.Broadcast();return ETGHeroStateResult::Success;
}

ETGHeroStateResult UTGHeroStateSubsystem::TryRemoveUnits(FName UnitId,int32 Count)
{
    if(IsArmyBattleLocked())return ETGHeroStateResult::GameplayBlocked;
    if(Count<=0)return ETGHeroStateResult::InvalidAmount;
    const int32 Index=FindStack(UnitId);
    if(Index==INDEX_NONE)return ETGHeroStateResult::SquadNotFound;
    auto& Stack=State.Army[Index];
    if(Count>Stack.Count)return ETGHeroStateResult::NotEnoughUnits;
    Stack.Count-=Count;
    if(Stack.Count==0)State.Army.RemoveAt(Index);
    OnHeroStateChanged.Broadcast();return ETGHeroStateResult::Success;
}

TArray<FTGBattleSquad> UTGHeroStateSubsystem::BuildBattleArmy() const
{
    TArray<FTGBattleSquad> Army;
    for(const auto& Stack:State.Army)
    {
        FTGBattleSquad Squad;Squad.SquadId=Stack.SquadId;Squad.UnitId=Stack.UnitId;
        Squad.Count=Stack.Count;Squad.WoundedUnitHealth=Stack.WoundedUnitHealth;
        Army.Add(Squad);
    }
    return Army;
}

bool UTGHeroStateSubsystem::LockArmyForBattle(FName EncounterId)
{
    if(EncounterId.IsNone()||IsArmyBattleLocked()||State.Army.IsEmpty())return false;
    BattleEncounter=EncounterId;BattleArmy=State.Army;return true;
}

void UTGHeroStateSubsystem::CancelBattleSnapshot()
{BattleEncounter=NAME_None;BattleArmy.Reset();}

bool UTGHeroStateSubsystem::ApplyBattleResults(FName EncounterId,const TArray<FTGBattleSquadResult>& Results,TArray<FString>& Errors)
{
    Errors.Reset();
    if(!IsArmyBattleLocked()||EncounterId!=BattleEncounter)
    {Errors.Add(TEXT("No matching campaign battle snapshot."));return false;}
    if(State.Army.Num()!=BattleArmy.Num())
    {Errors.Add(TEXT("Campaign army changed during battle."));return false;}
    TMap<FName,const FTGBattleSquadResult*> AlliedResults;
    for(const auto& Result:Results)
    {
        if(Result.TeamId==1)continue;
        if(Result.TeamId!=0||AlliedResults.Contains(Result.SquadId))
        {Errors.Add(TEXT("Battle results contain an invalid side or duplicate allied squad."));return false;}
        AlliedResults.Add(Result.SquadId,&Result);
    }
    if(AlliedResults.Num()!=BattleArmy.Num())
    {Errors.Add(TEXT("Battle results do not cover the complete campaign army."));return false;}
    TArray<FTGHeroArmyStack> Survivors;
    for(int32 Index=0;Index<BattleArmy.Num();++Index)
    {
        const auto& Before=BattleArmy[Index];const auto& Current=State.Army[Index];
        if(Current.SquadId!=Before.SquadId||Current.UnitId!=Before.UnitId||Current.Count!=Before.Count||Current.WoundedUnitHealth!=Before.WoundedUnitHealth)
        {Errors.Add(TEXT("Campaign army no longer matches its battle snapshot."));return false;}
        const auto* Found=AlliedResults.Find(Before.SquadId);const auto* Result=Found?*Found:nullptr;
        const auto* Row=FindUnitData(Before.UnitId);
        if(!Result||!Row||Result->UnitId!=Before.UnitId||Result->InitialCount!=Before.Count
            ||Result->SurvivingCount<0||Result->SurvivingCount>Before.Count
            ||Result->WoundedUnitHealth<0||Result->WoundedUnitHealth>Row->MaxHealth
            ||(Result->SurvivingCount==0&&Result->WoundedUnitHealth!=0))
        {Errors.Add(TEXT("An allied battle result has invalid identity, count or wounded health."));return false;}
        if(Result->SurvivingCount>0)
        {
            auto Stack=Before;Stack.Count=Result->SurvivingCount;
            Stack.WoundedUnitHealth=Result->WoundedUnitHealth==Row->MaxHealth?0:Result->WoundedUnitHealth;
            Survivors.Add(Stack);
        }
    }
    State.Army=MoveTemp(Survivors);CancelBattleSnapshot();OnHeroStateChanged.Broadcast();return true;
}

UTGHeroStateSubsystem* UTGHeroStateLibrary::GetHeroState(const UObject* WorldContextObject)
{
    auto* GI=UGameplayStatics::GetGameInstance(WorldContextObject);
    return GI?GI->GetSubsystem<UTGHeroStateSubsystem>():nullptr;
}

void UTGHeroStateSubsystem::ExportCampaignState(FTGHeroState& Hero,TArray<FString>& Treasures) const
{ Hero=State;Treasures=CollectedTreasures.Array();Treasures.Sort(); }
bool UTGHeroStateSubsystem::ValidateCampaignState(const FTGHeroState& Hero,const TArray<FString>& Treasures,FString& Error) const
{
    if(Hero.Gold<0 || Hero.Leadership<0 || Hero.Army.Num()>MaxArmySlots || Treasures.Num()>10000)
    {Error=TEXT("Invalid hero totals.");return false;}
    TSet<FName> Squads,Types;
    for(const auto& Stack:Hero.Army)
    {
        const auto* Row=FindUnitData(Stack.UnitId);
        if(!Row || Stack.SquadId.IsNone() || Squads.Contains(Stack.SquadId) || Types.Contains(Stack.UnitId)
            || Stack.Count<=0 || Stack.Count>CapacityAtLeadership(*Row,Hero.Leadership)
            || Stack.WoundedUnitHealth<0 || Stack.WoundedUnitHealth>=Row->MaxHealth)
        {Error=TEXT("Invalid campaign army.");return false;}
        Squads.Add(Stack.SquadId);Types.Add(Stack.UnitId);
    }
    TSet<FString> Keys;
    for(const auto& Key:Treasures)
    {
        FString Map,Id;
        if(Key.Len()>512 || !Key.Split(TEXT(":"),&Map,&Id) || !Map.StartsWith(TEXT("/Game/")) || Id.IsEmpty() || Keys.Contains(Key))
        {Error=TEXT("Invalid treasure ledger.");return false;}
        Keys.Add(Key);
    }
    return true;
}
void UTGHeroStateSubsystem::ApplyValidatedCampaignState(const FTGHeroState& Hero,const TArray<FString>& Treasures)
{ State=Hero;CollectedTreasures=TSet<FString>(Treasures);CancelBattleSnapshot(); }
