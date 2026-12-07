#include "TGWorldContextMenu.h"
#include "TGExplorationCameraComponent.h"

#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CapsuleComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

UTGWorldContextMenu::UTGWorldContextMenu(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetIsFocusable(true);
}

void UTGWorldContextMenu::Configure(AActor* Target, FVector2D InScreenPosition, bool bAttack, bool bRecruit, bool bTalk)
{
    bAttackAction = bAttack;
    bRecruitAction = bRecruit;
    bTalkAction = bTalk;
    ScreenPosition = InScreenPosition;
    IconTarget = Target;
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
    ActionIcons = Cast<UHorizontalBox>(GetWidgetFromName(TEXT("ActionIcons")));
    if (ActionIcons)
    {
        const auto SetAvailable = [this](const TCHAR* Name, bool bAvailable)
        {
            if (auto* Button = GetWidgetFromName(FName(Name)))
                Button->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        };
        SetAvailable(TEXT("Btn_Attack"), bAttackAction);
        SetAvailable(TEXT("Btn_Recruit"), bRecruitAction);
        SetAvailable(TEXT("Btn_Talk"), bTalkAction);
        if (auto* Popup = GetWidgetFromName(TEXT("Popup"))) PopupSlot = Cast<UCanvasPanelSlot>(Popup->Slot);
        LastViewportSize = FIntPoint::ZeroValue;
        PlaceIconPopup();
        return;
    }
    if (bDesignerMenu) return;
    int32 Width = 0, Height = 0;
    if (auto* PC = GetOwningPlayer()) PC->GetViewportSize(Width, Height);
    const double Scale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
    if (PopupSlot) PopupSlot->SetPosition(FVector2D(
        FMath::Clamp((ScreenPosition.X + 8) / Scale, 0.0, FMath::Max(0.0, Width / Scale - 230)),
        FMath::Clamp((ScreenPosition.Y + 8) / Scale, 0.0, FMath::Max(0.0, Height / Scale - 90))));
}

void UTGWorldContextMenu::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (ActionIcons) PlaceIconPopup();
}

void UTGWorldContextMenu::PlaceIconPopup()
{
    auto* PC = GetOwningPlayer();
    if (!PC || !PopupSlot) return;
    FIntPoint Viewport;
    PC->GetViewportSize(Viewport.X, Viewport.Y);
    if (Viewport == LastViewportSize || Viewport.X <= 0 || Viewport.Y <= 0) return;
    LastViewportSize = Viewport;

    ActionIcons->ForceLayoutPrepass();
    const FVector2D Size = ActionIcons->GetDesiredSize();
    const double Scale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
    const FVector2D View = FVector2D(Viewport) / Scale;
    const FVector2D Pointer = ScreenPosition / Scale;
    FBox2D TargetBounds(Pointer, Pointer);
    const auto* Target = IconTarget.Get();
    const auto* Capsule = Target ? Target->FindComponentByClass<UCapsuleComponent>() : nullptr;
    if (Capsule)
    {
        const FVector Origin = Capsule->GetComponentLocation();
        const double Radius = Capsule->GetScaledCapsuleRadius();
        const double Height = Capsule->GetScaledCapsuleHalfHeight();
        const FQuat ViewRotation = PC->GetControlRotation().Quaternion();
        const FVector Right = ViewRotation.GetRightVector() * Radius;
        const FVector Vertical(0, 0, Height);
        for (const FVector& Point : {Origin + Right, Origin - Right, Origin + Vertical, Origin - Vertical})
        {
            FVector2D Projected;
            if (PC->ProjectWorldLocationToScreen(Point, Projected, true)) TargetBounds += Projected / Scale;
        }
    }

    constexpr double Inset = 7.0;
    constexpr double Gap = 12.0;
    FVector2D Position(TargetBounds.Max.X + Gap, Pointer.Y - Size.Y * .5);
    const double Left = TargetBounds.Min.X - Gap - Size.X;
    if (Position.X + Size.X > View.X - Inset)
    {
        Position.X = Left;
        if (Left < Inset)
        {
            Position.X = Pointer.X - Size.X * .5;
            Position.Y = TargetBounds.Min.Y - Gap - Size.Y;
            if (Position.Y < Inset) Position.Y = TargetBounds.Max.Y + Gap;
        }
    }
    Position.X = FMath::Clamp(Position.X, Inset, FMath::Max(Inset, View.X - Inset - Size.X));
    Position.Y = FMath::Clamp(Position.Y, Inset, FMath::Max(Inset, View.Y - Inset - Size.Y));
    PopupSlot->SetSize(Size);
    PopupSlot->SetPosition(Position);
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
    if (ActionIcons && Event.GetEffectingButton() == EKeys::RightMouseButton)
    {
        if (auto* PC = GetOwningPlayer(); PC && !ActionIcons->GetCachedGeometry().IsUnderLocation(Event.GetScreenSpacePosition()))
            if (auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>())
            {
                Camera->RetargetOrDismissContextMenu();
                return FReply::Handled();
            }
        RequestClose();
        return FReply::Handled();
    }
    if (bDesignerMenu) return Super::NativeOnMouseButtonDown(Geometry, Event);
    if (Event.GetEffectingButton() == EKeys::RightMouseButton)
    { RequestClose(); return FReply::Handled(); }
    return Super::NativeOnMouseButtonDown(Geometry, Event);
}
