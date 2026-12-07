#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TGWidgetEditingLibrary.generated.h"

class UWidget;
class UDataTable;
class UStaticMesh;
class UTexture2D;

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
    UFUNCTION(BlueprintCallable, Category="Development|Localization", meta=(DevelopmentOnly))
    static FText MakeLocalizableText(const FString& Key, const FString& Source);
    UFUNCTION(BlueprintCallable, Category="Development|Localization", meta=(DevelopmentOnly))
    static int32 LocalizeTextLiteral(UObject* BlueprintAsset, const FString& Source, const FString& Key);
    UFUNCTION(BlueprintCallable, Category="Development|Localization", meta=(DevelopmentOnly))
    static TArray<FText> GetUnitNames(const UDataTable* UnitData);
    UFUNCTION(BlueprintCallable, Category="Development|Unit Data", meta=(DevelopmentOnly))
    static bool SetUnitWeaponUpgrade(UDataTable* UnitData, FName UnitId, const TArray<FName>& QuestIds,
        UStaticMesh* Weapon, const FTransform& MeshCorrection);
    UFUNCTION(BlueprintCallable, Category="Development|Unit Data", meta=(DevelopmentOnly))
    static bool SetUnitQuestRewards(UDataTable* UnitData, FName UnitId, int32 AttackBonus, UTexture2D* Portrait);
};
