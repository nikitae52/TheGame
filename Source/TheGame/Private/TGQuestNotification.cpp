#include "TGQuestNotification.h"
#include "TGExplorationHUDSubsystem.h"
#include "TGExplorationCameraComponent.h"
#include "TGClickNavigationComponent.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "JRPGPrototype.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"

UTGQuestNotificationWidget::UTGQuestNotificationWidget(const FObjectInitializer& Initializer)
    : Super(Initializer)
    , ReadyStatus(NSLOCTEXT("QuestNotice", "Ready", "Цілі виконано"))
    , CompletedStatus(NSLOCTEXT("QuestNotice", "Completed", "Завдання виконано"))
    , TurnInHint(NSLOCTEXT("QuestNotice", "Return", "Поверніться до замовника по нагороду."))
    , GoldRewardFormat(NSLOCTEXT("QuestNotice", "Gold", "+{0} золота"))
{
    SetIsFocusable(false);
}

void UTGQuestNotificationWidget::SetNotification(const FTGQuestNotification& Notification)
{
    Data = Notification;
    RefreshNotification();
}

void UTGQuestNotificationWidget::RefreshNotification_Implementation()
{
    const bool bCompleted = Data.Kind == ETGQuestNotificationKind::Completed;
    const bool bHasGold = bCompleted && Data.GoldReward > 0;
    const FText Detail = bHasGold ? FText::Format(GoldRewardFormat, FText::AsNumber(Data.GoldReward))
        : bCompleted ? FText::GetEmpty() : TurnInHint;
    if (Text_Status) Text_Status->SetText(bCompleted ? CompletedStatus : ReadyStatus);
    if (Text_Title) Text_Title->SetText(Data.Title);
    if (Text_Detail) Text_Detail->SetText(Detail);
    const auto SetVisible = [](UWidget* Widget, bool bVisible)
    {
        if (Widget) Widget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    };
    SetVisible(Image_Ready, !bCompleted);
    SetVisible(Image_Completed, bCompleted);
    SetVisible(Image_Coins, bHasGold && !Detail.IsEmpty());
    SetVisible(DetailRow ? static_cast<UWidget*>(DetailRow.Get()) : Text_Detail.Get(), !Detail.IsEmpty());
    UpdateTextWrap();
}

void UTGQuestNotificationWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (!NoticeWidth || !NoticeBody || !Image_Frame || Geometry.GetLocalSize().X <= 0.f) return;

    const float Width = FMath::Clamp(Geometry.GetLocalSize().X - 36.0, 1.0, 730.0);
    if (!FMath::IsNearlyEqual(CurrentWidth, Width))
    {
        CurrentWidth = Width;
        NoticeWidth->SetWidthOverride(Width);
        UpdateTextWrap();
    }

    const FVector2D Size = Image_Frame->GetCachedGeometry().GetLocalSize();
    if (Size.X > 0 && Size.Y > 0 && !Size.Equals(FrameSize))
        if (auto* Material = Image_Frame->GetDynamicMaterial())
        {
            Material->SetScalarParameterValue(TEXT("PanelWidth"), Size.X);
            Material->SetScalarParameterValue(TEXT("PanelHeight"), Size.Y);
            FrameSize = Size;
        }
}

void UTGQuestNotificationWidget::UpdateTextWrap() const
{
    if (!NoticeBody || !DetailRow || CurrentWidth <= 0.f) return;

    const auto* BodySlot = Cast<UOverlaySlot>(NoticeBody->Slot);
    float UsedWidth = BodySlot ? BodySlot->GetPadding().GetTotalSpaceAlong<Orient_Horizontal>() : 0.f;
    // The final child fills the space left by the fixed icon and divider slots.
    for (int32 Index = 0; Index < NoticeBody->GetChildrenCount() - 1; ++Index)
        if (auto* Child = NoticeBody->GetChildAt(Index))
        {
            Child->ForceLayoutPrepass();
            const auto* ChildSlot = Cast<UHorizontalBoxSlot>(Child->Slot);
            UsedWidth += Child->GetDesiredSize().X;
            if (ChildSlot) UsedWidth += ChildSlot->GetPadding().GetTotalSpaceAlong<Orient_Horizontal>();
        }

    const float TextWidth = FMath::Max(1.f, CurrentWidth - UsedWidth);
    if (Text_Status) Text_Status->SetWrapTextAt(TextWidth);
    if (Text_Title) Text_Title->SetWrapTextAt(TextWidth);
    float CoinWidth = 0.f;
    if (DetailRow->GetVisibility() != ESlateVisibility::Collapsed && Image_Coins
        && Image_Coins->GetVisibility() != ESlateVisibility::Collapsed)
        if (auto* CoinSlot = Cast<UHorizontalBoxSlot>(Image_Coins->Slot))
        {
            Image_Coins->ForceLayoutPrepass();
            CoinWidth = Image_Coins->GetDesiredSize().X + CoinSlot->GetPadding().GetTotalSpaceAlong<Orient_Horizontal>();
        }
    if (Text_Detail) Text_Detail->SetWrapTextAt(FMath::Max(1.f, TextWidth - CoinWidth));
}

UTGQuestNotificationPresenter::UTGQuestNotificationPresenter()
{ WidgetClass=TSoftClassPtr<UTGQuestNotificationWidget>(FSoftObjectPath(TEXT("/Game/Prototype/UI/Quests/WBP_QuestNotification.WBP_QuestNotification_C"))); }
void UTGQuestNotificationPresenter::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    FWorldDelegates::OnWorldBeginTearDown.AddUObject(this,&ThisClass::OnWorldTearDown);
}
void UTGQuestNotificationPresenter::Deinitialize()
{
    FWorldDelegates::OnWorldBeginTearDown.RemoveAll(this);
    ReleaseWidget(false);Super::Deinitialize();
}
void UTGQuestNotificationPresenter::PlayerControllerChanged(APlayerController* NewController)
{ ReleaseWidget(true);Super::PlayerControllerChanged(NewController); }
void UTGQuestNotificationPresenter::OnWorldTearDown(UWorld* World)
{ if(Widget && Widget->GetWorld()==World)ReleaseWidget(true); }
void UTGQuestNotificationPresenter::ReleaseWidget(bool bRequeue)
{
    if(Widget)
    {
        if(bRequeue && GetLocalPlayer() && GetLocalPlayer()->GetGameInstance())
            if(auto* Quests=GetLocalPlayer()->GetGameInstance()->GetSubsystem<UTGQuestSubsystem>())Quests->RequeueNotification(ActiveNotification);
        Widget->RemoveFromParent();Widget=nullptr;
    }
    VisibleSeconds=0.f;
}
bool UTGQuestNotificationPresenter::CanPresent(APlayerController* PC) const
{
    if(!PC || !PC->GetWorld() || !PC->GetWorld()->IsGameWorld() || PC->GetWorld()->IsPaused())return false;
    const auto* GI=PC->GetGameInstance<UJRPGPrototypeGameInstance>();
    const auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);
    const auto* Camera=PC->FindComponentByClass<UTGExplorationCameraComponent>();
    const auto* Nav=PC->FindComponentByClass<UTGClickNavigationComponent>();
    return !(GI && GI->IsInBattle()) && HUD && HUD->bHUDShown && !HUD->GetActiveMenu()
        && !UTGQuestJournalLibrary::IsJournalOpen(PC) && !(Nav && Nav->bUIBlocked)
        && !(Camera && (Camera->GetContextMenu() || Camera->GetDialogueCamera()));
}
void UTGQuestNotificationPresenter::Tick(float DeltaTime)
{
    auto* World=GetWorld();auto* GI=World?World->GetGameInstance():nullptr;
    auto* Quests=GI?GI->GetSubsystem<UTGQuestSubsystem>():nullptr;
    auto* PC=GetLocalPlayer()?GetLocalPlayer()->GetPlayerController(World):nullptr;
    if(!Quests)return;
    if(Widget && (Widget->GetWorld()!=World || Widget->GetOwningPlayer()!=PC))ReleaseWidget(true);
    if(Widget && !Quests->IsNotificationCurrent(ActiveNotification))ReleaseWidget(false);
    if(!CanPresent(PC))
    { if(Widget)Widget->SetVisibility(ESlateVisibility::Collapsed);return; }
    if(!Widget && Quests->GetPendingNotificationCount()>0)
    {
        auto* Class=WidgetClass.LoadSynchronous();
        if(!Class)return;
        auto* NewWidget=CreateWidget<UTGQuestNotificationWidget>(PC,Class);
        if(!NewWidget)return;
        FTGQuestNotification Notification;
        if(!Quests->DequeueNotification(Notification))return;
        Widget=NewWidget;ActiveNotification=Notification;VisibleSeconds=0;
        Widget->SetNotification(Notification);
        Widget->SetIsFocusable(false);Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        Widget->SetRenderOpacity(0);Widget->AddToPlayerScreen(10500);
        return; // Never spend a loading frame's DeltaTime before the first rendered frame.
    }
    if(!Widget)return;
    Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
    const float FadeIn=FMath::Max(0.f,Widget->FadeInDuration),FadeOut=FMath::Max(0.f,Widget->FadeOutDuration);
    const float Duration=FMath::Max(FadeIn+FadeOut+.25f,Widget->DisplayDuration);
    VisibleSeconds+=FMath::Clamp(DeltaTime,0.f,.25f);
    const float In=FadeIn>0?VisibleSeconds/FadeIn:1.f;
    const float Out=FadeOut>0?(Duration-VisibleSeconds)/FadeOut:1.f;
    Widget->SetRenderOpacity(FMath::Clamp(FMath::Min(In,Out),0.f,1.f));
    if(VisibleSeconds>=Duration)ReleaseWidget(false);
}
bool UTGQuestNotificationPresenter::IsTickable() const
{ return !IsTemplate() && GetLocalPlayer() && GetWorld() && GetWorld()->IsGameWorld(); }
TStatId UTGQuestNotificationPresenter::GetStatId() const
{ RETURN_QUICK_DECLARE_CYCLE_STAT(UTGQuestNotificationPresenter,STATGROUP_Tickables); }
