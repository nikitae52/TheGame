#include "TGWorldContextMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

UTGWorldContextMenu::UTGWorldContextMenu(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetIsFocusable(true);
}

void UTGWorldContextMenu::Configure(bool bEnemy, FVector2D InScreenPosition)
{
    bAttackAction = bEnemy;
    ScreenPosition = InScreenPosition;
}

FText UTGWorldContextMenu::GetActionText_Implementation() const
{
    return bAttackAction ? NSLOCTEXT("Exploration", "ContextAttack", "Атакувати")
        : NSLOCTEXT("Exploration", "ContextRecruit", "Найняти війська");
}

TSharedRef<SWidget> UTGWorldContextMenu::RebuildWidget()
{
    if (bDesignerMenu) return Super::RebuildWidget();
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("ContextWidgetTree"));
    if (!WidgetTree->RootWidget)
    {
        auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ContextRoot"));
        WidgetTree->RootWidget = Canvas;
        auto* Dismiss = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("DismissContext"));
        FButtonStyle Transparent;
        Transparent.Normal.DrawAs = Transparent.Hovered.DrawAs = Transparent.Pressed.DrawAs = ESlateBrushDrawType::NoDrawType;
        Dismiss->SetStyle(Transparent);
        Dismiss->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestClose);
        auto* Back = Canvas->AddChildToCanvas(Dismiss);
        Back->SetAnchors(FAnchors(0, 0, 1, 1)); Back->SetOffsets(FMargin(0));

        auto* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ContextBackground"));
        Border->SetBrushColor(FLinearColor(0.025f, 0.025f, 0.032f, 0.98f));
        Border->SetPadding(FMargin(6));
        PopupSlot = Canvas->AddChildToCanvas(Border);
        PopupSlot->SetSize(FVector2D(230, 90));
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(); Border->SetContent(Column);
        auto* Title = WidgetTree->ConstructWidget<UTextBlock>();
        Title->SetText(bAttackAction ? NSLOCTEXT("Exploration", "ContextEnemy", "Ворог")
            : NSLOCTEXT("Exploration", "ContextRecruiter", "Вербувальник"));
        auto Font = Title->GetFont(); Font.Size = 13; Title->SetFont(Font);
        Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.72f)));
        Column->AddChildToVerticalBox(Title)->SetPadding(FMargin(8, 3, 8, 8));
        ActionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ContextAction"));
        ActionButton->SetBackgroundColor(bAttackAction ? FLinearColor(0.55f, 0.07f, 0.045f) : FLinearColor(0.3f, 0.23f, 0.09f));
        ActionButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ChooseAction);
        auto* Action = WidgetTree->ConstructWidget<UTextBlock>();
        Action->SetText(GetActionText()); Font.Size = 15; Action->SetFont(Font);
        Action->SetColorAndOpacity(FSlateColor(FLinearColor(1, 0.94f, 0.8f)));
        ActionButton->SetContent(Action);
        auto* ActionSlot = Column->AddChildToVerticalBox(ActionButton);
        ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    return Super::RebuildWidget();
}

void UTGWorldContextMenu::NativeConstruct()
{
    Super::NativeConstruct();
    if (bDesignerMenu) return;
    int32 Width = 0, Height = 0;
    if (auto* PC = GetOwningPlayer()) PC->GetViewportSize(Width, Height);
    const double Scale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
    if (PopupSlot) PopupSlot->SetPosition(FVector2D(
        FMath::Clamp((ScreenPosition.X + 8) / Scale, 0.0, FMath::Max(0.0, Width / Scale - 230)),
        FMath::Clamp((ScreenPosition.Y + 8) / Scale, 0.0, FMath::Max(0.0, Height / Scale - 90))));
}

void UTGWorldContextMenu::ChooseAction_Implementation() { OnActionChosen.Broadcast(); }
void UTGWorldContextMenu::RequestClose_Implementation() { OnCloseRequested.Broadcast(); }
UButton* UTGWorldContextMenu::GetActionButton_Implementation() const { return ActionButton; }

FReply UTGWorldContextMenu::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (bDesignerMenu) return Super::NativeOnPreviewKeyDown(Geometry, Event);
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::SpaceBar)
    { RequestClose(); return FReply::Handled(); }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UTGWorldContextMenu::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (bDesignerMenu) return Super::NativeOnMouseButtonDown(Geometry, Event);
    if (Event.GetEffectingButton() == EKeys::RightMouseButton)
    { RequestClose(); return FReply::Handled(); }
    return Super::NativeOnMouseButtonDown(Geometry, Event);
}
