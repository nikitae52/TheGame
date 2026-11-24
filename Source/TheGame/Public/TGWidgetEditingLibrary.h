#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TGWidgetEditingLibrary.generated.h"

class UWidget;

/** Editor automation accessors; runtime menus do not call these functions. */
UCLASS()
class THEGAME_API UTGWidgetEditingLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Development|Widget Editing", meta=(DevelopmentOnly))
    static UObject* GetDesignerTree(UObject* WidgetBlueprint);
    UFUNCTION(BlueprintCallable, Category="Development|Widget Editing", meta=(DevelopmentOnly))
    static void SetDesignerRoot(UObject* Tree, UWidget* Root);
    UFUNCTION(BlueprintCallable, Category="Development|Widget Editing", meta=(DevelopmentOnly))
    static void SetDesignerVariable(UWidget* Widget, bool bVariable);
};
