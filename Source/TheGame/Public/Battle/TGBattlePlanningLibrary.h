#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Battle/TGBattleScenario.h"
#include "TGBattlePlanningLibrary.generated.h"

class ATGHexGridManager;

/** Pure planning shared by the editor tool and actual battle initialization. */
UCLASS()
class THEGAME_API UTGBattlePlanningLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Battle Constructor")
    static bool ValidateArmyData(const FTGBattleRequest& Request, TArray<FString>& Errors);

    UFUNCTION(BlueprintCallable, Category="Battle Constructor")
    static bool ResolveDeployment(ATGHexGridManager* Grid, const FTGBattleRequest& Request,
        TArray<FTGBattlePlacementEntry>& Plan, TArray<FString>& Errors, bool bIgnoreExistingUnits = false);

    UFUNCTION(BlueprintPure, Category="Battle Constructor")
    static UDataTable* GetUnitTable(const FTGBattleRequest& Request);

    static TArray<FTGBattleHex> GetStartZone(const ATGHexGridManager* Grid, const FTGBattleRequest& Request, int32 TeamId);
    static bool IsProtectedStartHex(const ATGHexGridManager* Grid, const FTGBattleRequest& Request, int32 Q, int32 R);
};
