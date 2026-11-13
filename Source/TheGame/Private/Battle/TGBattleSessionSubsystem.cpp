#include "Battle/TGBattleSessionSubsystem.h"

#include "Battle/TGBattlePlanningLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

bool UTGBattleSessionSubsystem::QueueBattle(const FTGBattleRequest& Request, TArray<FString>& Errors)
{
    Errors.Reset();
    if (bQueued) { Errors.Add(TEXT("A battle is already queued. Cancel it before replacing it.")); return false; }
    if (!UTGBattlePlanningLibrary::ValidateArmyData(Request, Errors)) return false;
    const FString Map = Request.ArenaMap.ToSoftObjectPath().GetLongPackageName();
    if (Map.IsEmpty() || !FPackageName::DoesPackageExist(Map))
    { Errors.Add(TEXT("The requested arena map does not exist.")); return false; }
    Pending = Request;
    bQueued = true;
    LastResults.Reset();
    return true;
}

bool UTGBattleSessionSubsystem::LaunchBattle(const FTGBattleRequest& Request, TArray<FString>& Errors)
{
    if (!GetWorld() || !GetWorld()->IsGameWorld())
    { Errors = {TEXT("LaunchBattle requires a running game world.")}; return false; }
    if (!QueueBattle(Request, Errors)) return false;
    UGameplayStatics::OpenLevel(GetWorld(), FName(*Request.ArenaMap.ToSoftObjectPath().GetLongPackageName()), true,
        TEXT("game=/Script/TheGame.TGBattleGameMode"));
    return true;
}

bool UTGBattleSessionSubsystem::LaunchScenario(UTGBattleScenario* Scenario, TArray<FString>& Errors)
{
    if (!Scenario) { Errors = {TEXT("Battle scenario is missing.")}; return false; }
    return LaunchBattle(Scenario->Battle, Errors);
}

void UTGBattleSessionSubsystem::CancelQueuedBattle()
{
    Pending = FTGBattleRequest();
    bQueued = false;
}

bool UTGBattleSessionSubsystem::ClaimForWorld(const UWorld* World, FTGBattleRequest& OutRequest)
{
    if (!bQueued || !World) return false;
    const FString Expected = FPackageName::GetShortName(Pending.ArenaMap.ToSoftObjectPath().GetLongPackageName());
    if (UGameplayStatics::GetCurrentLevelName(World, true) != Expected) return false;
    OutRequest = Pending;
    CancelQueuedBattle();
    return true;
}
