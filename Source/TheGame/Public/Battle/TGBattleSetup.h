#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGGameMode.h"
#include "Battle/TGBattleScenario.h"
#include "TGBattleSetup.generated.h"

/** Optional level-local entry point for testing a preset without open-world integration. */
UCLASS()
class THEGAME_API ATGBattleSetup : public AActor
{
    GENERATED_BODY()
public:
    ATGBattleSetup();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Constructor") TObjectPtr<UTGBattleScenario> Scenario = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Constructor") bool bUseInPlay = true;
    UFUNCTION(CallInEditor, Category="Battle Constructor") void OpenConstructor();
};

/** Standalone arena entry point. The world subsystem starts the round when deployment is complete. */
UCLASS()
class THEGAME_API ATGBattleGameMode : public ATGGameMode
{
    GENERATED_BODY()
public:
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};
