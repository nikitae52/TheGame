#include "Battle/TGBattleWorldSubsystem.h"

#include "Battle/TGBattlePlanningLibrary.h"
#include "Battle/TGBattleSessionSubsystem.h"
#include "Battle/TGBattleSetup.h"
#include "TGHexGridManager.h"
#include "TGPlayerController.h"
#include "TGUnit.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogTGBattleConstructor, Log, All);

bool UTGBattleWorldSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId UTGBattleWorldSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTGBattleWorldSubsystem, STATGROUP_Tickables);
}

bool UTGBattleWorldSubsystem::IsTickable() const
{
    return !IsTemplate() && State == ETGBattlePreparation::WaitingForGrid;
}

void UTGBattleWorldSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    auto* Session = World.GetGameInstance() ? World.GetGameInstance()->GetSubsystem<UTGBattleSessionSubsystem>() : nullptr;
    if (Session && Session->ClaimForWorld(&World, Request))
    {
        State = ETGBattlePreparation::WaitingForGrid;
        return;
    }
    // Explicit command-line override is useful for isolated tests and designer launches.
    FString ScenarioPath;
    if (FParse::Value(FCommandLine::Get(), TEXT("TGBattleScenario="), ScenarioPath))
    {
        auto* Scenario = LoadObject<UTGBattleScenario>(nullptr, *ScenarioPath);
        State = ETGBattlePreparation::WaitingForGrid;
        if (!Scenario) { Fail({TEXT("Command-line battle scenario could not be loaded.")}); return; }
        Request = Scenario->Battle;
        return;
    }
    ATGBattleSetup* Setup = nullptr;
    for (TActorIterator<ATGBattleSetup> It(&World); It; ++It)
        if (It->bUseInPlay)
        {
            if (Setup) { State = ETGBattlePreparation::WaitingForGrid; Fail({TEXT("More than one active Battle Setup actor in the level.")}); return; }
            Setup = *It;
        }
    if (Setup)
    {
        State = ETGBattlePreparation::WaitingForGrid;
        if (!Setup->Scenario) { Fail({TEXT("Battle Setup has no scenario assigned.")}); return; }
        Request = Setup->Scenario->Battle;
    }
}

bool UTGBattleWorldSubsystem::ProtectsHex(const ATGHexGridManager* Grid, int32 Q, int32 R) const
{
    return IsManagedBattle() && UTGBattlePlanningLibrary::IsProtectedStartHex(Grid, Request, Q, R);
}

void UTGBattleWorldSubsystem::Tick(float DeltaTime)
{
    if (State != ETGBattlePreparation::WaitingForGrid) return;
    WaitingSeconds += DeltaTime;
    TArray<ATGHexGridManager*> Grids;
    for (TActorIterator<ATGHexGridManager> It(GetWorld()); It; ++It) Grids.Add(*It);
    if (Grids.Num() > 1) { Fail({TEXT("Managed battle requires exactly one hex grid.")}); return; }
    auto* PC = Cast<ATGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));
    if (Grids.Num() == 1 && Grids[0]->HasActorBegunPlay() && PC && PC->HasActorBegunPlay()) Prepare(Grids[0]);
    else if (WaitingSeconds > 30.f) Fail({TEXT("Battle preparation timed out: grid or tactical player controller is missing.")});
}

void UTGBattleWorldSubsystem::Fail(const TArray<FString>& Errors)
{
    State = ETGBattlePreparation::Failed;
    PreparationErrors = Errors;
    for (const FString& Error : Errors)
    {
        UE_LOG(LogTGBattleConstructor, Error, TEXT("%s"), *Error);
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 120.f, FColor::Red, NSLOCTEXT("Encounter", "BattlePreparationFailed", "Не вдалося підготувати бій. Подробиці в журналі гри.").ToString());
    }
    OnBattlePrepared.Broadcast(false, PreparationErrors);
}

void UTGBattleWorldSubsystem::Prepare(ATGHexGridManager* Grid)
{
    State = ETGBattlePreparation::Preparing;
    TArray<FString> Errors;
    if (!UTGBattlePlanningLibrary::ResolveDeployment(Grid, Request, Deployment, Errors, Request.bReplaceLevelUnits))
    { Fail(Errors); return; }
    TArray<ATGUnit*> Existing;
    for (TActorIterator<ATGUnit> It(GetWorld()); It; ++It) Existing.Add(*It);
    if (!Request.bReplaceLevelUnits && !Existing.IsEmpty())
    { Fail({TEXT("The arena already contains units. Enable Replace Level Units or use an empty arena.")}); return; }

    UDataTable* Table = UTGBattlePlanningLibrary::GetUnitTable(Request);
    TArray<TSubclassOf<ATGUnit>> Classes;
    for (const auto& Entry : Deployment)
    {
        const auto* Row = Table->FindRow<FUnitDataRow>(Entry.Squad.UnitId, TEXT("Battle spawn"));
        UClass* Class = Row && Row->UnitClass ? Row->UnitClass.Get() : Request.DefaultUnitClass.LoadSynchronous();
        if (!Class || !Class->IsChildOf(ATGUnit::StaticClass()) || Class->HasAnyClassFlags(CLASS_Abstract))
        { Fail({Entry.Squad.SquadId.ToString() + TEXT(": no usable unit actor class.")}); return; }
        Classes.Add(Class);
    }

    // Keep existing actors intact until every new squad has successfully been created.
    for (int32 I = 0; I < Deployment.Num(); ++I)
    {
        const auto& Entry = Deployment[I];
        const FTransform Transform(FRotator(0, Entry.FacingYaw, 0), Entry.WorldLocation);
        auto* Unit = GetWorld()->SpawnActorDeferred<ATGUnit>(Classes[I], Transform, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Unit)
        {
            for (const auto& Pair : SpawnedSquads) if (IsValid(Pair.Value)) Pair.Value->Destroy();
            SpawnedSquads.Reset();
            Fail({Entry.Squad.SquadId.ToString() + TEXT(": actor creation failed; preparation was rolled back.")});
            return;
        }
        Unit->UnitDataTable = Table;
        Unit->UnitID = Entry.Squad.UnitId;
        Unit->TeamID = Entry.TeamId;
        Unit->MaxUnitCount = Entry.Squad.Count;
        Unit->FinishSpawning(Transform);
        Unit->ApplyBattleInitialState(Entry.Squad.Count, Entry.Squad.WoundedUnitHealth, Entry.FacingYaw);
        Unit->CurrentHexIndex = Entry.HexIndex;
        SpawnedSquads.Add(Entry.Squad.SquadId, Unit);
    }
    for (auto* Unit : Existing) Unit->Destroy();
    for (auto& Tile : Grid->HexGridData) Tile.OccupyingUnit = nullptr;
    for (const auto& Entry : Deployment) Grid->HexGridData[Entry.HexIndex].OccupyingUnit = SpawnedSquads[Entry.Squad.SquadId];

    State = ETGBattlePreparation::Ready;
    UE_LOG(LogTGBattleConstructor, Display, TEXT("BATTLE_PREPARED encounter=%s allies=%d enemies=%d"),
        *Request.EncounterId.ToString(), Request.Allies.Num(), Request.Enemies.Num());
    auto* PC = CastChecked<ATGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));
    GetWorld()->GetTimerManager().ClearTimer(PC->BattleStartTimerHandle);
    PC->StartNewRound();
    OnBattlePrepared.Broadcast(true, PreparationErrors);
}

TArray<FTGBattleSquadResult> UTGBattleWorldSubsystem::CaptureResults()
{
    TArray<FTGBattleSquadResult> Results;
    if (State != ETGBattlePreparation::Ready) return Results;
    for (const auto& Entry : Deployment)
    {
        FTGBattleSquadResult Result;
        Result.SquadId = Entry.Squad.SquadId; Result.UnitId = Entry.Squad.UnitId;
        Result.TeamId = Entry.TeamId; Result.InitialCount = Entry.Squad.Count;
        const TObjectPtr<ATGUnit>* Stored = SpawnedSquads.Find(Result.SquadId);
        if (Stored && IsValid(Stored->Get()) && (*Stored)->Health > 0)
        { Result.SurvivingCount = (*Stored)->UnitCount; Result.WoundedUnitHealth = (*Stored)->Health; }
        Results.Add(Result);
    }
    if (auto* Session = GetWorld()->GetGameInstance()->GetSubsystem<UTGBattleSessionSubsystem>()) Session->LastResults = Results;
    return Results;
}
