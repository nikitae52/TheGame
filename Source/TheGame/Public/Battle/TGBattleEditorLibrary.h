#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TGBattleEditorLibrary.generated.h"

class UTGBattleScenario;

/** Editor entry point; runtime battle preparation has no editor dependency. */
UCLASS()
class THEGAME_API UTGBattleEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Battle Constructor|Editor")
    static void OpenBattleConstructor(UTGBattleScenario* Scenario = nullptr);

    /** Editor automation: routes input only to the constructor's own Slate window. */
    UFUNCTION(BlueprintCallable, Category="Battle Constructor|Editor")
    static bool TestConstructorClick(float WindowX, float WindowY);

    UFUNCTION(BlueprintCallable, Category="Battle Constructor|Editor")
    static bool TestConstructorText(const FString& Text, bool bCommit = true);

    UFUNCTION(BlueprintCallable, Category="Battle Constructor|Editor")
    static bool SaveConstructorScreenshot(const FString& Filename);

    UFUNCTION(BlueprintPure, Category="Battle Constructor|Editor")
    static FString GetConstructorStatus();

    UFUNCTION(BlueprintCallable, Category="Battle Constructor|Editor")
    static bool TestConstructorLaunch();
};
