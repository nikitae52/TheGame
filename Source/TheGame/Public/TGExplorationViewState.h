#pragma once

#include "CoreMinimal.h"
#include "TGExplorationViewState.generated.h"

/** View preferences only; captured input locks, mouse buttons and paths never survive travel. */
USTRUCT(BlueprintType)
struct THEGAME_API FTGExplorationViewState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    bool bValid = false;

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    bool bTopDown = false;

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    FRotator ThirdPersonRotation = FRotator::ZeroRotator;

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    float ThirdPersonArmLength = 230.0f;

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    bool bHasTopDownView = false;

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    FRotator TopDownRotation = FRotator(-60, 0, 0);

    UPROPERTY(BlueprintReadWrite, Category="Exploration|Camera")
    float TopDownArmLength = 1100.0f;
};
