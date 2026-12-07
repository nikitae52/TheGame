#include "TGWidgetEditingLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#if WITH_EDITOR
#include "BaseWidgetBlueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "TGUnit.h"
#endif

UObject* UTGWidgetEditingLibrary::GetDesignerTree(UObject* Asset)
{
#if WITH_EDITOR
    if (auto* Blueprint = Cast<UBaseWidgetBlueprint>(Asset))
    {
        Blueprint->Modify();
        if (!Blueprint->WidgetTree) Blueprint->WidgetTree = NewObject<UWidgetTree>(Blueprint, TEXT("WidgetTree"), RF_Transactional);
        return Blueprint->WidgetTree;
    }
#endif
    return nullptr;
}

void UTGWidgetEditingLibrary::SetDesignerRoot(UObject* Object, UWidget* Root)
{
#if WITH_EDITOR
    if (auto* Tree = Cast<UWidgetTree>(Object))
    {
        Tree->Modify(); Tree->RootWidget = Root;
    }
#endif
}

void UTGWidgetEditingLibrary::SetDesignerVariable(UWidget* Widget, bool bVariable)
{
#if WITH_EDITORONLY_DATA
    if (Widget) { Widget->Modify(); Widget->bIsVariable = bVariable; }
#endif
}

FText UTGWidgetEditingLibrary::MakeLocalizableText(const FString& Key, const FString& Source)
{
#if WITH_EDITOR
    // Python strings become culture-invariant FText unless an identity is assigned explicitly.
    return FText::ChangeKey(TEXT("TheGameAssets"), Key, FText::FromString(Source));
#else
    return FText::GetEmpty();
#endif
}

int32 UTGWidgetEditingLibrary::LocalizeTextLiteral(UObject* BlueprintAsset, const FString& Source, const FString& Key)
{
    int32 Updated = 0;
#if WITH_EDITOR
    auto* Blueprint = Cast<UBlueprint>(BlueprintAsset);
    if (!Blueprint || Source.IsEmpty() || Key.IsEmpty()) return Updated;

    TArray<UEdGraph*> Graphs;
    Blueprint->GetAllGraphs(Graphs);
    for (UEdGraph* Graph : Graphs)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            for (UEdGraphPin* Pin : Node->Pins)
            {
                if (Pin->Direction == EGPD_Input && Pin->LinkedTo.IsEmpty()
                    && Pin->DefaultTextValue.IsCultureInvariant() && Pin->DefaultTextValue.ToString() == Source)
                {
                    Node->Modify();
                    Pin->DefaultTextValue = MakeLocalizableText(Key, Source);
                    ++Updated;
                }
            }
        }
    }
    if (Updated > 0) Blueprint->MarkPackageDirty();
#endif
    return Updated;
}

TArray<FText> UTGWidgetEditingLibrary::GetUnitNames(const UDataTable* UnitData)
{
    TArray<FText> Names;
#if WITH_EDITOR
    if (UnitData && UnitData->GetRowStruct() == FUnitDataRow::StaticStruct())
    {
        for (const FName RowName : UnitData->GetRowNames())
        {
            if (const FUnitDataRow* Row = UnitData->FindRow<FUnitDataRow>(RowName, TEXT("Localization test")))
            {
                Names.Add(Row->UnitName);
            }
        }
    }
#endif
    return Names;
}

bool UTGWidgetEditingLibrary::SetUnitWeaponUpgrade(UDataTable* UnitData, FName UnitId, const TArray<FName>& QuestIds,
    UStaticMesh* Weapon, const FTransform& MeshCorrection)
{
#if WITH_EDITOR
    if (!UnitData || !Weapon || QuestIds.IsEmpty() || QuestIds.Contains(NAME_None)) return false;

    FUnitDataRow* Row = UnitData->FindRow<FUnitDataRow>(UnitId, TEXT("Set quest weapon upgrade"));
    if (!Row) return false;

    UnitData->Modify();
    Row->UpgradeWeaponQuestIds = QuestIds;
    Row->UpgradedMainWeapon = Weapon;
    Row->UpgradedWeaponRelativeTransform = MeshCorrection;
    UnitData->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}

bool UTGWidgetEditingLibrary::SetUnitQuestRewards(UDataTable* UnitData, FName UnitId, int32 AttackBonus, UTexture2D* Portrait)
{
#if WITH_EDITOR
    if (!UnitData || UnitData->GetRowStruct() != FUnitDataRow::StaticStruct() || AttackBonus < 0) return false;
    FUnitDataRow* Row = UnitData->FindRow<FUnitDataRow>(UnitId, TEXT("Set unit quest rewards"));
    if (!Row || Row->UpgradeWeaponQuestIds.IsEmpty()) return false;

    UnitData->Modify();
    Row->UpgradedAttackBonus = AttackBonus;
    Row->UpgradedProfilePortrait = Portrait;
    UnitData->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}
