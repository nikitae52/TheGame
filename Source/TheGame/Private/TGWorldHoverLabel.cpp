#include "TGWorldHoverLabel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

void UTGWorldHoverLabel::SetSpeakerName(FText Name)
{
    if(auto* Label=WidgetTree?Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("RecruiterLabel"))):nullptr)
        Label->SetText(FText::Format(NSLOCTEXT("Exploration","NPCHover","{0}\nПКМ — действия"),Name));
}

TSharedRef<SWidget> UTGWorldHoverLabel::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("HoverWidgetTree"));
    if (!WidgetTree->RootWidget)
    {
        auto* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HoverBackground"));
        Border->SetBrushColor(FLinearColor(0.025f, 0.02f, 0.014f, 0.94f));
        Border->SetPadding(FMargin(12, 8));
        auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RecruiterLabel"));
        Label->SetText(NSLOCTEXT("Exploration", "RecruiterHover", "Рекрутер\nПКМ — действия"));
        auto Font = Label->GetFont(); Font.Size = 15;
        Label->SetFont(Font);
        Label->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.86f, 0.56f)));
        Border->SetContent(Label);
        WidgetTree->RootWidget = Border;
    }
    SetIsFocusable(false);
    SetVisibility(ESlateVisibility::HitTestInvisible);
    return Super::RebuildWidget();
}
