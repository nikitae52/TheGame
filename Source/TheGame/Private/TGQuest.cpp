#include "TGQuest.h"
#include "TGInteractionNPC.h"
#include "TGHeroStateSubsystem.h"
#include "TGTreasure.h"
#include "JRPGPrototype.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Components/SceneComponent.h"
#include "UObject/UnrealType.h"
#include "Misc/SecureHash.h"

FString UTGQuestSubsystem::MapName(const TSoftObjectPtr<UWorld>& Map)
{ return UWorld::RemovePIEPrefix(Map.ToSoftObjectPath().GetLongPackageName()); }
FString UTGQuestSubsystem::TargetKey(const FString& Map, FName Id)
{ return UWorld::RemovePIEPrefix(Map) + TEXT(":") + Id.ToString(); }

bool UTGQuestDefinition::ValidateQuest(FString& Error) const
{
    Error.Reset();
    if (QuestId.IsNone() || Title.IsEmpty() || Objectives.IsEmpty() || GoldReward < 0
        || (bAutoStart && AutoStartMap.IsNull()))
    { Error = TEXT("Quest needs an ID, title, objectives, non-negative reward and an auto-start map when enabled."); return false; }
    TSet<FName> Ids;
    for (const auto& Objective : Objectives)
    {
        if (Objective.ObjectiveId.IsNone() || Ids.Contains(Objective.ObjectiveId) || Objective.Text.IsEmpty()
            || Objective.Targets.IsEmpty() || (Objective.Type != ETGQuestObjectiveType::DefeatEncounter
                && Objective.Type != ETGQuestObjectiveType::CollectTreasure))
        { Error = TEXT("Each objective needs a unique ID, text, supported type and at least one target."); return false; }
        Ids.Add(Objective.ObjectiveId);
        TSet<FString> Targets;
        for (const auto& Target : Objective.Targets)
        {
            const FString Key = UTGQuestSubsystem::TargetKey(UTGQuestSubsystem::MapName(Target.Map), Target.TargetId);
            if (Target.Map.IsNull() || Target.TargetId.IsNone() || Targets.Contains(Key))
            { Error = TEXT("Targets need a map and ID; duplicate targets within an objective are not allowed."); return false; }
            Targets.Add(Key);
        }
    }
    return true;
}

void UTGQuestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UTGHeroStateSubsystem>();
    auto* Hero = GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>();
    Hero->OnHeroStateChanged.AddUniqueDynamic(this, &ThisClass::HandleHeroChanged);
    Hero->OnCampaignReset.AddUniqueDynamic(this, &ThisClass::HandleCampaignReset);
}
void UTGQuestSubsystem::Deinitialize()
{
    if (auto* Hero = GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>())
    {
        Hero->OnHeroStateChanged.RemoveDynamic(this, &ThisClass::HandleHeroChanged);
        Hero->OnCampaignReset.RemoveDynamic(this, &ThisClass::HandleCampaignReset);
    }
    Super::Deinitialize();
}
UTGQuestDefinition* UTGQuestSubsystem::GetQuestDefinition(FName Id) const
{ const auto* Found = Definitions.Find(Id); return Found ? Found->Get() : nullptr; }
ETGQuestStatus UTGQuestSubsystem::GetQuestStatus(FName Id) const
{ const auto* Found = Progress.Find(Id); return Found ? Found->Status : ETGQuestStatus::Unavailable; }
FTGQuestProgress UTGQuestSubsystem::GetQuestProgress(FName Id) const
{ const auto* Found = Progress.Find(Id);if(Found)return *Found;FTGQuestProgress Empty;Empty.Status=ETGQuestStatus::Unavailable;return Empty; }

bool UTGQuestSubsystem::RegisterQuest(UTGQuestDefinition* Quest)
{
    FString Error;
    if (bMutating || !IsValid(Quest) || !Quest->ValidateQuest(Error))
    { UE_LOG(LogTemp, Warning, TEXT("Quest registration failed: %s"), *Error); return false; }
    if (auto* Existing = GetQuestDefinition(Quest->QuestId); Existing && Existing != Quest) return false;
    TGuardValue<bool> Guard(bMutating, true);
    Definitions.Add(Quest->QuestId, Quest);
    auto& State = Progress.FindOrAdd(Quest->QuestId);
    if (State.Status == ETGQuestStatus::Available && Quest->bAutoStart && GetWorld()
        && UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) == MapName(Quest->AutoStartMap))
        State.Status = ETGQuestStatus::Active;
    Reconcile(); OnQuestsChanged.Broadcast(); return true;
}

bool UTGQuestSubsystem::HasTarget(ETGQuestObjectiveType Type, const FTGQuestTarget& Target) const
{
    const FString Key = TargetKey(MapName(Target.Map), Target.TargetId);
    if (Type == ETGQuestObjectiveType::DefeatEncounter) return EncounterVictories.Contains(Key);
    const auto* Hero = GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>();
    return Hero && Hero->HasCollectedTreasure(Key);
}

bool UTGQuestSubsystem::CanUseGiver(FName Id, ATGInteractionNPC* Giver) const
{
    const auto* Quest = GetQuestDefinition(Id);
    auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
    const auto* Hero = GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>();
    const auto* GI = Cast<UJRPGPrototypeGameInstance>(GetGameInstance());
    return Quest && IsValid(Giver) && PC && Giver->GetWorld() == PC->GetWorld()
        && Giver->IsInInteractionRange(PC->GetPawn()) && Giver->QuestOffers.Contains(Quest)
        && Hero && !Hero->IsArmyBattleLocked() && !(GI && GI->IsInBattle());
}
bool UTGQuestSubsystem::TryAcceptQuest(FName Id, ATGInteractionNPC* Giver)
{
    if (bMutating || GetQuestStatus(Id) != ETGQuestStatus::Available || !CanUseGiver(Id, Giver)) return false;
    TGuardValue<bool> Guard(bMutating, true);
    Progress.FindChecked(Id).Status = ETGQuestStatus::Active;
    Reconcile(); OnQuestsChanged.Broadcast(); return true;
}
bool UTGQuestSubsystem::CompleteQuest(FName Id)
{
    auto* Quest = GetQuestDefinition(Id);
    auto* State = Progress.Find(Id);
    auto* Hero = GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>();
    if (!Quest || !State || State->Status != ETGQuestStatus::ReadyToTurnIn || !Hero) return false;
    // Mark before the economy notification; bMutating rejects reentrant completion/acceptance.
    State->Status = ETGQuestStatus::Completed;
    if (Hero->TryChangeGold(Quest->GoldReward) != ETGHeroStateResult::Success)
    { State->Status = ETGQuestStatus::ReadyToTurnIn; return false; }
    QueueNotification(Id, ETGQuestNotificationKind::Completed);
    return true;
}
bool UTGQuestSubsystem::TryTurnInQuest(FName Id, ATGInteractionNPC* Giver)
{
    if (bMutating || !CanUseGiver(Id, Giver)) return false;
    TGuardValue<bool> Guard(bMutating, true);
    if (!CompleteQuest(Id)) return false;
    OnQuestsChanged.Broadcast(); return true;
}

void UTGQuestSubsystem::Reconcile()
{
    for (const auto& Pair : Definitions)
    {
        const auto* Quest = Pair.Value.Get();
        auto& State = Progress.FindChecked(Pair.Key);
        if (State.Status != ETGQuestStatus::Active && State.Status != ETGQuestStatus::ReadyToTurnIn) continue;
        State.ObjectiveCounts.Reset(); bool bAll = true;
        for (const auto& Objective : Quest->Objectives)
        {
            int32 Count = 0;
            for (const auto& Target : Objective.Targets) if (HasTarget(Objective.Type, Target)) ++Count;
            State.ObjectiveCounts.Add(Count); bAll &= Count == Objective.Targets.Num();
        }
        const auto PreviousStatus = State.Status;
        State.Status = bAll ? ETGQuestStatus::ReadyToTurnIn : ETGQuestStatus::Active;
        if (bAll && Quest->bAutoComplete) CompleteQuest(Pair.Key);
        else if (bAll && PreviousStatus != ETGQuestStatus::ReadyToTurnIn)
            QueueNotification(Pair.Key, ETGQuestNotificationKind::ReadyToTurnIn);
    }
}
void UTGQuestSubsystem::RefreshProgress()
{
    if (bMutating) return;
    TGuardValue<bool> Guard(bMutating, true);
    Reconcile(); OnQuestsChanged.Broadcast();
}
void UTGQuestSubsystem::HandleHeroChanged() { RefreshProgress(); }
void UTGQuestSubsystem::RecordEncounterVictory(FName Map, FName Id)
{
    if (bMutating || Map.IsNone() || Id.IsNone()) return;
    const FString Key = TargetKey(Map.ToString(), Id);
    if (EncounterVictories.Contains(Key)) return;
    EncounterVictories.Add(Key); RefreshProgress();
}
void UTGQuestSubsystem::HandleCampaignReset()
{
    if (bMutating) return;
    TGuardValue<bool> Guard(bMutating, true);
    EncounterVictories.Reset(); Progress.Reset();
    PendingNotifications.Reset(); ++NotificationGeneration;
    for (const auto& Pair : Definitions)
    {
        auto& State = Progress.Add(Pair.Key);
        if (Pair.Value->bAutoStart && GetWorld()
            && UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) == MapName(Pair.Value->AutoStartMap))
            State.Status = ETGQuestStatus::Active;
    }
    Reconcile(); OnQuestsChanged.Broadcast();
}

void UTGQuestSubsystem::QueueNotification(FName Id, ETGQuestNotificationKind Kind)
{
    const auto* Quest=GetQuestDefinition(Id);
    if(!Quest)return;
    // A completed quest supersedes its undelivered return-to-NPC message.
    PendingNotifications.RemoveAll([Id](const FTGQuestNotification& Item){return Item.QuestId==Id;});
    FTGQuestNotification Item;
    Item.QuestId=Id;Item.Kind=Kind;Item.GoldReward=Quest->GoldReward;Item.CampaignGeneration=NotificationGeneration;
    Item.Title=Quest->NotificationTitle.IsEmpty()?Quest->Title:Quest->NotificationTitle;
    PendingNotifications.Add(Item);
}
bool UTGQuestSubsystem::IsNotificationCurrent(const FTGQuestNotification& Item) const
{
    return Item.CampaignGeneration==NotificationGeneration && GetQuestStatus(Item.QuestId)==
        (Item.Kind==ETGQuestNotificationKind::Completed?ETGQuestStatus::Completed:ETGQuestStatus::ReadyToTurnIn);
}
bool UTGQuestSubsystem::DequeueNotification(FTGQuestNotification& Item)
{
    if(bMutating)return false;
    while(!PendingNotifications.IsEmpty())
    {
        Item=PendingNotifications[0];PendingNotifications.RemoveAt(0);
        if(IsNotificationCurrent(Item))return true;
    }
    return false;
}
void UTGQuestSubsystem::RequeueNotification(const FTGQuestNotification& Item)
{
    if(!IsNotificationCurrent(Item) || PendingNotifications.ContainsByPredicate([&Item](const FTGQuestNotification& Other)
        {return Other.QuestId==Item.QuestId && Other.Kind==Item.Kind;}))return;
    PendingNotifications.Insert(Item,0);
}

namespace
{
    FString QuestSignature(const UTGQuestDefinition* Quest)
    {
        FString Text=FString::Printf(TEXT("%s|%lld|%d|%d|%s"),*Quest->QuestId.ToString(),Quest->GoldReward,
            Quest->bAutoComplete,Quest->bAutoStart,*UTGQuestSubsystem::MapName(Quest->AutoStartMap));
        TArray<FString> Objectives;
        for(const auto& Objective:Quest->Objectives)
        {
            TArray<FString> Targets;
            for(const auto& Target:Objective.Targets)Targets.Add(UTGQuestSubsystem::TargetKey(UTGQuestSubsystem::MapName(Target.Map),Target.TargetId));
            Targets.Sort();Objectives.Add(Objective.ObjectiveId.ToString()+TEXT("|")+FString::FromInt(int32(Objective.Type))+TEXT("|")+FString::Join(Targets,TEXT(";")));
        }
        Objectives.Sort();Text+=TEXT("|")+FString::Join(Objectives,TEXT("\n"));
        return FMD5::HashAnsiString(*Text);
    }
    TArray<int32> SavedQuestCounts(const UTGQuestDefinition* Quest,const TSet<FString>& Victories,const TSet<FString>& Treasures)
    {
        TArray<int32> Counts;
        for(const auto& Objective:Quest->Objectives)
        {
            int32 Count=0;
            for(const auto& Target:Objective.Targets)
                if((Objective.Type==ETGQuestObjectiveType::DefeatEncounter?Victories:Treasures).Contains(
                    UTGQuestSubsystem::TargetKey(UTGQuestSubsystem::MapName(Target.Map),Target.TargetId)))++Count;
            Counts.Add(Count);
        }
        return Counts;
    }
}
bool UTGQuestSubsystem::ExportCampaignState(TArray<FTGQuestSavedEntry>& Entries,TArray<FString>& Victories) const
{
    if(bMutating)return false;
    Entries.Reset();Victories=EncounterVictories.Array();Victories.Sort();
    for(const auto& Pair:Definitions)
    {
        if(!Pair.Value || !Pair.Value->GetPathName().StartsWith(TEXT("/Game/")))return false;
        FTGQuestSavedEntry Entry;Entry.Definition=Pair.Value;Entry.QuestId=Pair.Key;
        Entry.Status=GetQuestStatus(Pair.Key);Entry.DefinitionSignature=QuestSignature(Pair.Value);Entries.Add(Entry);
    }
    Entries.Sort([](const auto& A,const auto& B){return A.QuestId.LexicalLess(B.QuestId);});return true;
}
bool UTGQuestSubsystem::ValidateCampaignState(const TArray<FTGQuestSavedEntry>& Entries,const TArray<FString>& Victories,const TArray<FString>& Treasures,FString& Error)
{
    if(Entries.Num()>1000 || Victories.Num()>10000){Error=TEXT("Quest ledger too large.");return false;}
    TSet<FString> Wins(Victories),Loot(Treasures);
    if(Wins.Num()!=Victories.Num()){Error=TEXT("Duplicate victories.");return false;}
    for(const auto& Key:Victories)
    {FString Map,Id;if(Key.Len()>512 || !Key.Split(TEXT(":"),&Map,&Id) || !Map.StartsWith(TEXT("/Game/")) || Id.IsEmpty()){Error=TEXT("Invalid victory identity.");return false;}}
    TSet<FName> Ids;
    for(const auto& Entry:Entries)
    {
        auto* Quest=Entry.Definition.LoadSynchronous();FString Why;
        if(!Quest || !Quest->ValidateQuest(Why) || Entry.QuestId!=Quest->QuestId || Ids.Contains(Entry.QuestId)
            || Entry.DefinitionSignature!=QuestSignature(Quest) || Entry.Status==ETGQuestStatus::Unavailable
            || uint8(Entry.Status)>uint8(ETGQuestStatus::Completed))
        {Error=TEXT("Quest definition missing or incompatible.");return false;}
        Ids.Add(Entry.QuestId);
        const auto Counts=SavedQuestCounts(Quest,Wins,Loot);bool bAll=true;
        for(int32 I=0;I<Counts.Num();++I)bAll &= Counts[I]==Quest->Objectives[I].Targets.Num();
        if((Entry.Status==ETGQuestStatus::Active && bAll)
            || ((Entry.Status==ETGQuestStatus::ReadyToTurnIn || Entry.Status==ETGQuestStatus::Completed) && !bAll))
        {Error=TEXT("Quest status contradicts its recorded targets.");return false;}
    }
    return true;
}
void UTGQuestSubsystem::ApplyValidatedCampaignState(const TArray<FTGQuestSavedEntry>& Entries,const TArray<FString>& Victories,const TArray<FString>& Treasures)
{
    TGuardValue<bool> Guard(bMutating,true);
    Definitions.Reset();Progress.Reset();EncounterVictories=TSet<FString>(Victories);
    PendingNotifications.Reset();++NotificationGeneration;
    const TSet<FString> Loot(Treasures);
    for(const auto& Entry:Entries)
    {
        auto* Quest=Entry.Definition.Get();check(Quest);
        Definitions.Add(Entry.QuestId,Quest);
        auto& State=Progress.Add(Entry.QuestId);State.Status=Entry.Status;
        if(Entry.Status!=ETGQuestStatus::Available)State.ObjectiveCounts=SavedQuestCounts(Quest,EncounterVictories,Loot);
    }
}
void UTGQuestSubsystem::ClearCampaignState()
{
    Definitions.Reset();Progress.Reset();EncounterVictories.Reset();PendingNotifications.Reset();++NotificationGeneration;
}

TArray<FQuestJournalEntryViewData> UTGQuestSubsystem::GetJournalEntries(bool bShowCompleted) const
{
    TArray<FQuestJournalEntryViewData> Entries;
    TArray<FName> Ids; Definitions.GetKeys(Ids);
    Ids.Sort([this](FName A, FName B) {
        const auto* QA=GetQuestDefinition(A); const auto* QB=GetQuestDefinition(B);
        return QA->bMainQuest != QB->bMainQuest ? QA->bMainQuest : A.LexicalLess(B);
    });
    for (FName Id : Ids)
    {
        const auto* Quest = GetQuestDefinition(Id); const auto& State = Progress.FindChecked(Id);
        if (State.Status == ETGQuestStatus::Available || State.Status == ETGQuestStatus::Unavailable
            || (!bShowCompleted && State.Status == ETGQuestStatus::Completed)) continue;
        FQuestJournalEntryViewData Entry;
        Entry.QuestId=Id; Entry.bCompleted=State.Status==ETGQuestStatus::Completed;
        Entry.Title=FText::Format(Quest->bMainQuest ? NSLOCTEXT("Quest","MainTitle","Основне завдання: {0}")
            : NSLOCTEXT("Quest","SideTitle","Додаткове завдання: {0}"),Quest->Title);
        Entry.Description=Quest->Description;
        if(State.Status==ETGQuestStatus::ReadyToTurnIn)
            Entry.Description=FText::Format(NSLOCTEXT("Quest","TurnIn","{0}\n\nЦілі виконано. Поверніться до того, хто дав завдання."),Entry.Description);
        Entry.RewardText=FText::Format(Entry.bCompleted ? NSLOCTEXT("Quest","RewardClaimed","Отримано золота: {0}")
            : NSLOCTEXT("Quest","Reward","Золото: {0}"),FText::AsNumber(Quest->GoldReward));
        if (!Quest->ExtraRewardText.IsEmpty())
            Entry.RewardText = FText::Format(INVTEXT("{0}\n{1}"), Entry.RewardText, Quest->ExtraRewardText);
        for(int32 I=0;I<Quest->Objectives.Num();++I)
        {
            const auto& Objective=Quest->Objectives[I];
            const int32 Count=State.ObjectiveCounts.IsValidIndex(I)?State.ObjectiveCounts[I]:0;
            FQuestJournalObjectiveViewData View;
            View.Text=FText::Format(NSLOCTEXT("Quest","Count","{0} — {1}/{2}"),Objective.Text,FText::AsNumber(Count),FText::AsNumber(Objective.Targets.Num()));
            View.bCompleted=Count==Objective.Targets.Num();Entry.Objectives.Add(View);
            for(const auto& Target:Objective.Targets)
            {
                FQuestJournalObjectiveViewData TargetView;
                TargetView.Text=Target.Label.IsEmpty()?FText::FromName(Target.TargetId):Target.Label;
                TargetView.bCompleted=HasTarget(Objective.Type,Target);Entry.Objectives.Add(TargetView);
            }
        }
        Entries.Add(Entry);
    }
    return Entries;
}

ATGQuestSetup::ATGQuestSetup() { SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("QuestSetup"))); }
void ATGQuestSetup::BeginPlay()
{
    Super::BeginPlay();
    if(auto* System=GetGameInstance()->GetSubsystem<UTGQuestSubsystem>())
        for(const auto& Quest:Quests)System->RegisterQuest(Quest);
}
void ATGQuestSetup::AssignTargets()
{
#if WITH_EDITOR
    if(!GetWorld() || GetWorld()->IsGameWorld() || !EditQuest || !EditQuest->Objectives.IsValidIndex(EditObjectiveIndex)) return;
    const auto Type=EditQuest->Objectives[EditObjectiveIndex].Type;
    TArray<FTGQuestTarget> Targets;TSet<FString> Keys;
    for(const auto& Ref:EditTargets)
    {
        auto* Actor=Ref.Get();FName Id;
        if(Type==ETGQuestObjectiveType::CollectTreasure)
        {if(const auto* Treasure=Cast<ATGBuriedTreasure>(Actor))Id=Treasure->TreasureId;}
        else if(Actor)
        {if(const auto* Property=FindFProperty<FNameProperty>(Actor->GetClass(),TEXT("EncounterId")))Id=Property->GetPropertyValue_InContainer(Actor);}
        if(!Actor || Id.IsNone()){AuthoringResult=TEXT("Wrong actor type or empty target ID. Nothing changed.");return;}
        FTGQuestTarget Target;
        Target.Map=TSoftObjectPtr<UWorld>(Actor->GetWorld());Target.TargetId=Id;Target.Label=FText::FromString(Actor->GetActorLabel());
        const FString Key=UTGQuestSubsystem::TargetKey(UTGQuestSubsystem::MapName(Target.Map),Id);
        if(Keys.Contains(Key)){AuthoringResult=TEXT("Duplicate target. Nothing changed.");return;}
        Keys.Add(Key);Targets.Add(Target);
    }
    if(Targets.IsEmpty()){AuthoringResult=TEXT("Select at least one target. Nothing changed.");return;}
    EditQuest->Modify();EditQuest->Objectives[EditObjectiveIndex].Targets=MoveTemp(Targets);EditQuest->MarkPackageDirty();
    AuthoringResult=TEXT("Targets assigned. Save the quest Data Asset.");
#endif
}
