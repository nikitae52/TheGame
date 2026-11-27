#include "TGExplorationMenuHost.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

UTGExplorationMenuHost::UTGExplorationMenuHost(const FObjectInitializer& Initializer):Super(Initializer)
{SetIsFocusable(true);}

void UTGExplorationMenuHost::SetMenuContent(UUserWidget* Content, FName CloseButtonName, FKey InCloseShortcut)
{
    CloseShortcut = InCloseShortcut;
    auto* Root=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Root;
    auto* Blocker=WidgetTree->ConstructWidget<UButton>();
    FButtonStyle Style;Style.Normal.DrawAs=ESlateBrushDrawType::NoDrawType;Style.Hovered.DrawAs=ESlateBrushDrawType::NoDrawType;Style.Pressed.DrawAs=ESlateBrushDrawType::NoDrawType;
    Blocker->SetStyle(Style);
    auto* Back=Root->AddChildToCanvas(Blocker);Back->SetAnchors(FAnchors(0,0,1,1));Back->SetOffsets(FMargin(0));
    auto* Front=Root->AddChildToCanvas(Content);Front->SetAnchors(FAnchors(0,0,1,1));Front->SetOffsets(FMargin(0));
    Content->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if(auto* Close=Cast<UButton>(Content->WidgetTree->FindWidget(CloseButtonName)))
    {
        // Only this exploration instance: the original book's close graph requires a battle controller.
        Close->OnClicked.Clear();Close->OnClicked.AddUniqueDynamic(this,&ThisClass::RequestClose);
    }
}

void UTGExplorationMenuHost::RequestClose(){OnCloseRequested.Broadcast();}
FReply UTGExplorationMenuHost::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == CloseShortcut)
    {
        if (!Event.IsRepeat()) RequestClose();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
