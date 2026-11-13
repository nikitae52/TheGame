#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TGBattleScenario.generated.h"

class ATGUnit;
class UDataTable;

UENUM(BlueprintType)
enum class ETGBattlePlacement : uint8
{
    Automatic,
    Manual,
    Mixed
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGBattleHex
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Q = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 R = 0;

    FTGBattleHex() = default;
    FTGBattleHex(int32 InQ, int32 InR) : Q(InQ), R(InR) {}
    bool operator==(const FTGBattleHex& Other) const { return Q == Other.Q && R == Other.R; }
    friend uint32 GetTypeHash(const FTGBattleHex& Hex) { return HashCombine(::GetTypeHash(Hex.Q), ::GetTypeHash(Hex.R)); }
};

/** Reusable named deployment position. Coordinates belong to the arena's grid. */
USTRUCT(BlueprintType)
struct THEGAME_API FTGBattleStartSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SlotId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", ClampMax="1")) int32 TeamId = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FTGBattleHex Hex;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float FacingYaw = 0.f;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGBattleSquad
{
    GENERATED_BODY()

    /** Persistent army-stack ID, independent of unit type and actor name. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SquadId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName UnitId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 Count = 1;
    /** 0 means full health. Otherwise health of the one currently wounded soldier. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) int32 WoundedUnitHealth = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bManualHex = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FTGBattleHex StartHex;
    /** Optional alternative to StartHex; resolved through the layout's named slots. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName StartSlot;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bOverrideFacing = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float FacingYaw = 0.f;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGBattleLayout
{
    GENERATED_BODY()

    /** Ordered preferences. Empty arrays use opposite outer thirds of the grid. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGBattleHex> AllyStartHexes;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGBattleHex> EnemyStartHexes;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGBattleStartSlot> NamedSlots;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AllyFacingYaw = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float EnemyFacingYaw = 180.f;
    /** Keeps random obstacles off deployment cells, but never makes cliffs walkable. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bProtectStartHexes = true;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGBattleRequest
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName EncounterId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UWorld> ArenaMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/TopDown/Lvl_TopDown.Lvl_TopDown")));
    /** Null uses /Game/DT_HumanUnits. Never modified by the constructor. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UDataTable> UnitTable = nullptr;
    /** A unit row's UnitClass takes priority over this fallback. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftClassPtr<ATGUnit> DefaultUnitClass = TSoftClassPtr<ATGUnit>(FSoftObjectPath(TEXT("/Game/Blueprints/BP_TGUnit.BP_TGUnit_C")));
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ETGBattlePlacement Placement = ETGBattlePlacement::Automatic;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGBattleSquad> Allies;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGBattleSquad> Enemies;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FTGBattleLayout Layout;
    /** Only in a managed battle: replace the arena's demonstration units after successful preparation. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bReplaceLevelUnits = true;
};

/** Editable encounter preset; army arrays may be replaced by live world data before launch. */
UCLASS(BlueprintType)
class THEGAME_API UTGBattleScenario : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Constructor") FTGBattleRequest Battle;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGBattlePlacementEntry
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FTGBattleSquad Squad;
    UPROPERTY(BlueprintReadOnly) int32 TeamId = 0;
    UPROPERTY(BlueprintReadOnly) int32 HexIndex = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) FTGBattleHex Hex;
    UPROPERTY(BlueprintReadOnly) FVector WorldLocation = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float FacingYaw = 0.f;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGBattleSquadResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName SquadId;
    UPROPERTY(BlueprintReadOnly) FName UnitId;
    UPROPERTY(BlueprintReadOnly) int32 TeamId = 0;
    UPROPERTY(BlueprintReadOnly) int32 InitialCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 SurvivingCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 WoundedUnitHealth = 0;
};
