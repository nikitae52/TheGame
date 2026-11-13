#include "Battle/TGBattlePlanningLibrary.h"

#include "TGHexGridManager.h"
#include "TGUnit.h"

UDataTable* UTGBattlePlanningLibrary::GetUnitTable(const FTGBattleRequest& Request)
{
    return Request.UnitTable ? Request.UnitTable.Get() : LoadObject<UDataTable>(nullptr, TEXT("/Game/DT_HumanUnits"));
}

bool UTGBattlePlanningLibrary::ValidateArmyData(const FTGBattleRequest& Request, TArray<FString>& Errors)
{
    Errors.Reset();
    UDataTable* Table = GetUnitTable(Request);
    if (!Table || !Table->GetRowStruct() || !Table->GetRowStruct()->IsChildOf(FUnitDataRow::StaticStruct()))
    {
        Errors.Add(TEXT("Unit table is missing or has an incompatible row structure."));
        return false;
    }
    if (Request.Allies.IsEmpty()) Errors.Add(TEXT("Allied army has no squads."));
    if (Request.Enemies.IsEmpty()) Errors.Add(TEXT("Enemy army has no squads."));
    TSet<FName> Ids;
    for (int32 Team = 0; Team < 2; ++Team)
    {
        const auto& Army = Team == 0 ? Request.Allies : Request.Enemies;
        for (const auto& Squad : Army)
        {
            const FString Label = FString::Printf(TEXT("%s [%s]"), Team == 0 ? TEXT("Ally") : TEXT("Enemy"), *Squad.SquadId.ToString());
            if (Squad.SquadId.IsNone()) Errors.Add(Label + TEXT(": Squad ID is required."));
            else if (Ids.Contains(Squad.SquadId)) Errors.Add(Label + TEXT(": duplicate Squad ID."));
            Ids.Add(Squad.SquadId);
            if (Squad.Count < 1) Errors.Add(Label + TEXT(": count must be at least 1."));
            const FUnitDataRow* Row = Table->FindRow<FUnitDataRow>(Squad.UnitId, TEXT("Battle validation"), false);
            if (!Row) { Errors.Add(Label + TEXT(": unknown unit type ") + Squad.UnitId.ToString()); continue; }
            if (Row->MaxHealth < 1) Errors.Add(Label + TEXT(": unit has invalid maximum health."));
            if (Squad.WoundedUnitHealth < 0 || Squad.WoundedUnitHealth > Row->MaxHealth)
                Errors.Add(Label + TEXT(": wounded soldier health is outside the unit's health range."));
            if (int64(Squad.Count) * Row->MaxHealth > MAX_int32)
                Errors.Add(Label + TEXT(": total squad health exceeds the supported integer range."));
            if (!FMath::IsFinite(Squad.FacingYaw)) Errors.Add(Label + TEXT(": invalid facing direction."));
            if (Request.Placement == ETGBattlePlacement::Manual && !Squad.bManualHex && Squad.StartSlot.IsNone())
                Errors.Add(Label + TEXT(": manual mode requires a start hex or named slot."));
        }
    }
    TSet<FName> Slots;
    for (const auto& Slot : Request.Layout.NamedSlots)
    {
        if (Slot.SlotId.IsNone() || Slots.Contains(Slot.SlotId)) Errors.Add(TEXT("Named start slots must have unique nonempty IDs."));
        if (Slot.TeamId != 0 && Slot.TeamId != 1) Errors.Add(TEXT("Start slot team must be 0 or 1."));
        if (!FMath::IsFinite(Slot.FacingYaw)) Errors.Add(TEXT("Start slot has an invalid facing direction."));
        Slots.Add(Slot.SlotId);
    }
    if (!FMath::IsFinite(Request.Layout.AllyFacingYaw) || !FMath::IsFinite(Request.Layout.EnemyFacingYaw))
        Errors.Add(TEXT("Layout has an invalid facing direction."));
    return Errors.IsEmpty();
}

TArray<FTGBattleHex> UTGBattlePlanningLibrary::GetStartZone(const ATGHexGridManager* Grid, const FTGBattleRequest& Request, int32 TeamId)
{
    TArray<FTGBattleHex> Result = TeamId == 0 ? Request.Layout.AllyStartHexes : Request.Layout.EnemyStartHexes;
    if (!Result.IsEmpty() || !Grid) return Result;
    const int32 Band = FMath::Max(1, Grid->GridWidth / 3);
    for (int32 Q = 0; Q < Grid->GridWidth; ++Q)
    {
        if (TeamId == 0 ? Q >= Band : Q < Grid->GridWidth - Band) continue;
        const int32 Offset = Q >> 1;
        for (int32 R = -Offset; R < Grid->GridHeight - Offset; ++R) Result.Emplace(Q, R);
    }
    // Front row first, middle of that row first. No dependence on actor enumeration or randomness.
    Result.Sort([Grid, TeamId](const FTGBattleHex& A, const FTGBattleHex& B)
    {
        if (A.Q != B.Q) return TeamId == 0 ? A.Q > B.Q : A.Q < B.Q;
        const double Center = (Grid->GridHeight - 1) * .5 - (A.Q >> 1);
        const double DA = FMath::Abs(A.R - Center), DB = FMath::Abs(B.R - Center);
        return DA == DB ? A.R < B.R : DA < DB;
    });
    return Result;
}

bool UTGBattlePlanningLibrary::IsProtectedStartHex(const ATGHexGridManager* Grid, const FTGBattleRequest& Request, int32 Q, int32 R)
{
    if (!Request.Layout.bProtectStartHexes) return false;
    const FTGBattleHex Hex(Q, R);
    if (Request.Placement != ETGBattlePlacement::Manual &&
        (GetStartZone(Grid, Request, 0).Contains(Hex) || GetStartZone(Grid, Request, 1).Contains(Hex))) return true;
    if (Request.Placement != ETGBattlePlacement::Automatic)
    {
        for (const auto* Army : {&Request.Allies, &Request.Enemies})
            for (const auto& Squad : *Army)
            {
                if (!Squad.StartSlot.IsNone())
                {
                    const auto* Slot = Request.Layout.NamedSlots.FindByPredicate([&](const auto& S) { return S.SlotId == Squad.StartSlot; });
                    if (Slot && Slot->Hex == Hex) return true;
                }
                else if (Squad.bManualHex && Squad.StartHex == Hex) return true;
            }
    }
    return false;
}

bool UTGBattlePlanningLibrary::ResolveDeployment(ATGHexGridManager* Grid, const FTGBattleRequest& Request,
    TArray<FTGBattlePlacementEntry>& Plan, TArray<FString>& Errors, bool bIgnoreExistingUnits)
{
    Plan.Reset();
    if (!ValidateArmyData(Request, Errors)) return false;
    if (!Grid || Grid->HexGridData.IsEmpty()) { Errors.Add(TEXT("Battle grid is not ready.")); return false; }
    TArray<FTGBattlePlacementEntry> Candidate;

    auto IsWalkable = [Grid, &Request](int32 Index)
    {
        const auto& Tile = Grid->HexGridData[Index];
        return Tile.bIsWalkable || (Tile.bIsRandomObstacle && IsProtectedStartHex(Grid, Request, Tile.Q, Tile.R));
    };
    TMap<int32, FName> Reserved;
    TMap<FTGBattleHex, int32> Indices;
    for (int32 I = 0; I < Grid->HexGridData.Num(); ++I)
    {
        const auto& Tile = Grid->HexGridData[I];
        Indices.Add(FTGBattleHex(Tile.Q, Tile.R), I);
        if (!bIgnoreExistingUnits && IsValid(Tile.OccupyingUnit)) Reserved.Add(I, FName(TEXT("Existing unit")));
    }
    for (int32 Team = 0; Team < 2; ++Team)
        for (const auto& Squad : Team == 0 ? Request.Allies : Request.Enemies)
        {
            FTGBattlePlacementEntry Entry;
            Entry.Squad = Squad; Entry.TeamId = Team;
            Entry.FacingYaw = Squad.bOverrideFacing ? Squad.FacingYaw : Team == 0 ? Request.Layout.AllyFacingYaw : Request.Layout.EnemyFacingYaw;
            Candidate.Add(Entry);
        }

    // Reserve ALL fixed positions before filling either side's automatic positions.
    for (auto& Entry : Candidate)
    {
        const auto& Squad = Entry.Squad;
        if (Request.Placement == ETGBattlePlacement::Automatic || (!Squad.bManualHex && Squad.StartSlot.IsNone())) continue;
        FTGBattleHex Hex = Squad.StartHex;
        if (!Squad.StartSlot.IsNone())
        {
            const auto* Slot = Request.Layout.NamedSlots.FindByPredicate([&](const auto& S) { return S.SlotId == Squad.StartSlot; });
            if (!Slot || Slot->TeamId != Entry.TeamId)
            { Errors.Add(Squad.SquadId.ToString() + TEXT(": named start slot is missing or belongs to the other side.")); continue; }
            Hex = Slot->Hex;
            if (!Squad.bOverrideFacing) Entry.FacingYaw = Slot->FacingYaw;
        }
        const int32* Index = Indices.Find(Hex);
        if (!Index || !IsWalkable(*Index))
        { Errors.Add(FString::Printf(TEXT("%s: start hex (%d, %d) is missing or blocked."), *Squad.SquadId.ToString(), Hex.Q, Hex.R)); continue; }
        if (Reserved.Contains(*Index))
        { Errors.Add(Squad.SquadId.ToString() + TEXT(": start hex is already reserved by ") + Reserved[*Index].ToString()); continue; }
        Entry.HexIndex = *Index; Reserved.Add(*Index, Squad.SquadId);
    }
    if (!Errors.IsEmpty()) return false;

    const TArray<FTGBattleHex> Zones[2] = {GetStartZone(Grid, Request, 0), GetStartZone(Grid, Request, 1)};
    // A custom zone is configuration, so typos are errors rather than silently skipped cells.
    if (Request.Placement != ETGBattlePlacement::Manual)
        for (int32 Team = 0; Team < 2; ++Team)
            for (const auto& Hex : Zones[Team])
                if (!Indices.Contains(Hex)) Errors.Add(FString::Printf(TEXT("Team %d start zone contains nonexistent hex (%d, %d)."), Team, Hex.Q, Hex.R));
    if (!Errors.IsEmpty()) return false;
    for (auto& Entry : Candidate)
    {
        if (Entry.HexIndex == INDEX_NONE)
        {
            for (const auto& Hex : Zones[Entry.TeamId])
            {
                const int32* Index = Indices.Find(Hex);
                if (Index && IsWalkable(*Index) && !Reserved.Contains(*Index))
                { Entry.HexIndex = *Index; Reserved.Add(*Index, Entry.Squad.SquadId); break; }
            }
        }
        if (Entry.HexIndex == INDEX_NONE)
        { Errors.Add(Entry.Squad.SquadId.ToString() + TEXT(": not enough free deployment hexes for this side.")); continue; }
        const auto& Tile = Grid->HexGridData[Entry.HexIndex];
        Entry.Hex = FTGBattleHex(Tile.Q, Tile.R);
        Entry.WorldLocation = Tile.WorldLocation + FVector(0, 0, 20);
    }
    if (!Errors.IsEmpty()) return false;
    Plan = MoveTemp(Candidate);
    return true;
}
