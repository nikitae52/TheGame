#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Battle/TGBattleScenario.h"
#include "TGBattleSessionSubsystem.generated.h"

/** Carries value data through level travel. Does not retain actors from the previous world. */
UCLASS()
class THEGAME_API UTGBattleSessionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Battle Constructor")
    bool QueueBattle(const FTGBattleRequest& Request, TArray<FString>& Errors);

    /** Queue and travel to the requested arena using the constructor's game mode. */
    UFUNCTION(BlueprintCallable, Category="Battle Constructor")
    bool LaunchBattle(const FTGBattleRequest& Request, TArray<FString>& Errors);

    UFUNCTION(BlueprintCallable, Category="Battle Constructor")
    bool LaunchScenario(UTGBattleScenario* Scenario, TArray<FString>& Errors);

    UFUNCTION(BlueprintCallable, Category="Battle Constructor")
    void CancelQueuedBattle();

    UFUNCTION(BlueprintPure, Category="Battle Constructor") bool HasQueuedBattle() const { return bQueued; }
    UPROPERTY(BlueprintReadOnly, Category="Battle Constructor") TArray<FTGBattleSquadResult> LastResults;

    bool ClaimForWorld(const UWorld* World, FTGBattleRequest& OutRequest);

private:
    UPROPERTY(Transient) FTGBattleRequest Pending;
    bool bQueued = false;
};
