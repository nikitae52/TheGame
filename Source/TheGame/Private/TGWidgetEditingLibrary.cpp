#include "TGWidgetEditingLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#if WITH_EDITOR
#include "BaseWidgetBlueprint.h"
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
