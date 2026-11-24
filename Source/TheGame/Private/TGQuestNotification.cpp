#include "TGQuestNotification.h"
#include "TGExplorationHUDSubsystem.h"
#include "TGExplorationCameraComponent.h"
#include "TGClickNavigationComponent.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "JRPGPrototype.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"

UTGQuestNotificationWidget::UTGQuestNotificationWidget(const FObjectInitializer& Initializer):Super(Initializer)
{ SetIsFocusable(false); }
void UTGQuestNotificationWidget::SetNotification(const FTGQuestNotification& Notification)
{ Data=Notification;RefreshNotification(); }
void UTGQuestNotificationWidget::RefreshNotification_Implementation()
{
    const bool bCompleted=Data.Kind==ETGQuestNotificationKind::Completed;
    if(Text_Status)Text_Status->SetText(bCompleted?NSLOCTEXT("QuestNotice","Completed","Завдання виконано")
        :NSLOCTEXT("QuestNotice","Ready","Цілі виконано"));
    if(Text_Title)Text_Title->SetText(Data.Title);
    if(Text_Detail)Text_Detail->SetText(!bCompleted?NSLOCTEXT("QuestNotice","Return","Поверніться до замовника по нагороду.")
        :Data.GoldReward>0?FText::Format(NSLOCTEXT("QuestNotice","Gold","+{0} золота"),FText::AsNumber(Data.GoldReward))
        :NSLOCTEXT("QuestNotice","NoReward","Усі цілі виконано."));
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
