#include "QuestJournal/TGQuestJournalWidgets.h"

#include "QuestJournal/TGQuestJournalScroll.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/Image.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "TheGameQuestJournal"

void UTGQuestJournalRow::NativeConstruct()
{
    Super::NativeConstruct();
    Btn_Select->OnClicked.AddUniqueDynamic(this,&ThisClass::Clicked);
    Image_Focus->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent,14.f,FLinearColor(.34f,.17f,.055f,1),2.f));
    Image_Focus->SetVisibility(ESlateVisibility::Collapsed);
}
void UTGQuestJournalRow::NativeDestruct()
{
    if(Btn_Select)Btn_Select->OnClicked.RemoveDynamic(this,&ThisClass::Clicked);
    Super::NativeDestruct();
}
void UTGQuestJournalRow::SetRowData(const FQuestJournalEntryViewData& Data)
{
    QuestId=Data.QuestId;
    Text_Title->SetText(Data.Title);Btn_Select->SetToolTipText(Data.Title);
    const FLinearColor TitleColor=Data.bCompleted?FLinearColor(.28f,.20f,.105f,1):FLinearColor(.095f,.035f,.008f,1);
    Text_Title->SetColorAndOpacity(FSlateColor(TitleColor));
    auto TitleFont=Text_Title->GetFont();TitleFont.OutlineSettings.OutlineColor=TitleColor;Text_Title->SetFont(TitleFont);
    UTexture2D* Icon=LoadObject<UTexture2D>(nullptr,Data.bCompleted?
        TEXT("/Game/UI/QuestJournal/Textures/T_QJ_CheckRounded"):TEXT("/Game/UI/QuestJournal/Textures/T_QJ_Compass"));
    Image_Status->SetBrushFromTexture(Icon,true);
}
void UTGQuestJournalRow::SetSelected(bool bSelected)
{
    Image_Selection->SetVisibility(bSelected?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
}
void UTGQuestJournalRow::Clicked(){OnSelected.Broadcast(QuestId);}
void UTGQuestJournalRow::NativeOnAddedToFocusPath(const FFocusEvent& Event)
{
    Super::NativeOnAddedToFocusPath(Event);if(Image_Focus)Image_Focus->SetVisibility(ESlateVisibility::HitTestInvisible);
}
void UTGQuestJournalRow::NativeOnRemovedFromFocusPath(const FFocusEvent& Event)
{
    Super::NativeOnRemovedFromFocusPath(Event);if(Image_Focus)Image_Focus->SetVisibility(ESlateVisibility::Collapsed);
}

UTGQuestJournalWidget::UTGQuestJournalWidget(const FObjectInitializer& Initializer):Super(Initializer)
{
    SetIsFocusable(true);
}
void UTGQuestJournalWidget::NativeConstruct()
{
    Super::NativeConstruct();
    Btn_Close->OnClicked.AddUniqueDynamic(this,&ThisClass::RequestClose);
    SetAllNavigationRules(EUINavigationRule::Stop,NAME_None);
    Check_ShowCompleted->OnCheckStateChanged.AddUniqueDynamic(this,&ThisClass::CheckChanged);
    // Designer examples are discarded on the production path. Only caller-supplied data is shown.
    const auto Initial=QuestEntries;SetQuestEntries(Initial);
}
void UTGQuestJournalWidget::NativeDestruct()
{
    if(Btn_Close)Btn_Close->OnClicked.RemoveDynamic(this,&ThisClass::RequestClose);
    if(Check_ShowCompleted)Check_ShowCompleted->OnCheckStateChanged.RemoveDynamic(this,&ThisClass::CheckChanged);
    if(auto* Presenter=UTGQuestJournalLibrary::GetPresenter(GetOwningPlayer()))
        if(Presenter->GetJournal()==this)Presenter->CloseJournal();
    Super::NativeDestruct();
}
void UTGQuestJournalWidget::SetQuestEntries(const TArray<FQuestJournalEntryViewData>& Entries)
{
    const auto Copy=Entries;
    QuestEntries.Reset();TSet<FName> Ids;
    for(const auto& Entry:Copy)
    {
        if(Entry.QuestId.IsNone()||Ids.Contains(Entry.QuestId))
        {UE_LOG(LogTemp,Warning,TEXT("Quest Journal: ignored empty or duplicate display ID %s"),*Entry.QuestId.ToString());continue;}
        Ids.Add(Entry.QuestId);QuestEntries.Add(Entry);
    }
    if(!Scroll_QuestList)return;
    for(auto& Row:Rows)if(Row)Row->OnSelected.RemoveDynamic(this,&ThisClass::RowSelected);
    Rows.Reset();Scroll_QuestList->ClearChildren();
    if(!RowClass)RowClass=LoadClass<UTGQuestJournalRow>(nullptr,TEXT("/Game/UI/QuestJournal/WBP_QuestJournalRow.WBP_QuestJournalRow_C"));
    for(const auto& Entry:QuestEntries)
    {
        auto* Row=CreateWidget<UTGQuestJournalRow>(GetOwningPlayer(),RowClass);
        if(!Row)continue;
        auto* RowSlot=CastChecked<UScrollBoxSlot>(Scroll_QuestList->AddChild(Row));RowSlot->SetPadding(FMargin(0));
        Row->SetRowData(Entry);Row->OnSelected.AddUniqueDynamic(this,&ThisClass::RowSelected);Rows.Add(Row);
    }
    Text_EmptyList->SetVisibility(QuestEntries.IsEmpty()?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
    SetSelectedQuestId(Ids.Contains(SelectedQuestId)?SelectedQuestId:NAME_None);
    Scroll_QuestList->ScrollToStart();
}
bool UTGQuestJournalWidget::SetSelectedQuestId(FName Id)
{
    const bool Exists=QuestEntries.ContainsByPredicate([Id](const auto& E){return E.QuestId==Id;});
    SelectedQuestId=Exists?Id:NAME_None;
    for(auto& Row:Rows)if(Row)Row->SetSelected(Exists&&Row->QuestId==Id);
    RefreshDetails();
    if(Scroll_Details)Scroll_Details->ScrollToStart();
    return Exists;
}
void UTGQuestJournalWidget::RowSelected(FName Id)
{
    if(Id!=SelectedQuestId&&SetSelectedQuestId(Id))OnQuestSelected.Broadcast(Id);
}
bool UTGQuestJournalWidget::SetQuestDetails(FName Id,const TArray<FQuestJournalObjectiveViewData>& Objectives,FText Description,FText RewardText)
{
    auto* Entry=QuestEntries.FindByPredicate([Id](const auto& E){return E.QuestId==Id;});
    if(!Entry)return false;
    Entry->Objectives=Objectives;Entry->Description=Description;Entry->RewardText=RewardText;
    if(SelectedQuestId==Id)RefreshDetails();
    return true;
}
void UTGQuestJournalWidget::RefreshDetails()
{
    if(!Details_Content)return;
    const auto* Entry=QuestEntries.FindByPredicate([this](const auto& E){return E.QuestId==SelectedQuestId;});
    Details_Content->SetVisibility(Entry?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
    Text_EmptyDetails->SetVisibility(Entry?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
    Text_Objectives->SetText(FText::GetEmpty());Text_Description->SetText(FText::GetEmpty());Text_Reward->SetText(FText::GetEmpty());
    if(!Entry)return;
    FText Objectives=FText::GetEmpty();
    for(const auto& Objective:Entry->Objectives)
    {
        const FText Line=FText::Format(Objective.bCompleted?LOCTEXT("CompleteObjective","[+] {0}"):LOCTEXT("Objective","• {0}"),Objective.Text);
        Objectives=Objectives.IsEmpty()?Line:FText::Format(LOCTEXT("ObjectiveLines","{0}\n{1}"),Objectives,Line);
    }
    Text_Objectives->SetText(Objectives);
    Text_Description->SetText(Entry->Description);Text_Reward->SetText(Entry->RewardText);
    Heading_Reward->SetVisibility(Entry->RewardText.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
    Text_Reward->SetVisibility(Entry->RewardText.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
    Details_Content->InvalidateLayoutAndVolatility();
    ForceLayoutPrepass();
}
void UTGQuestJournalWidget::SetShowCompletedChecked(bool bChecked)
{
    if(!Check_ShowCompleted)return;
    TGuardValue<bool> Guard(bUpdatingCheckbox,true);Check_ShowCompleted->SetIsChecked(bChecked);
}
void UTGQuestJournalWidget::CheckChanged(bool bChecked){if(!bUpdatingCheckbox)OnShowCompletedChanged.Broadcast(bChecked);}
void UTGQuestJournalWidget::RequestClose(){OnCloseRequested.Broadcast();}

FReply UTGQuestJournalWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(Event.GetKey()==EKeys::Escape){RequestClose();return FReply::Handled();}
    if(Event.GetKey()==EKeys::Tab)
    {
        TArray<UWidget*> Targets;
        for(auto& Row:Rows)if(Row)Targets.Add(Row->Btn_Select.Get());
        Targets.Add(Check_ShowCompleted);Targets.Add(Btn_Close);
        int32 Index=INDEX_NONE;
        for(int32 I=0;I<Targets.Num();++I)if(Targets[I]&&(Targets[I]->HasUserFocus(GetOwningPlayer())||Targets[I]->HasUserFocusedDescendants(GetOwningPlayer())))Index=I;
        const int32 Next=(Index+(Event.IsShiftDown()?-1:1)+Targets.Num())%Targets.Num();
        if(Targets.IsValidIndex(Next)&&Targets[Next])Targets[Next]->SetUserFocus(GetOwningPlayer());
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
FReply UTGQuestJournalWidget::NativeOnKeyDown(const FGeometry&,const FKeyEvent&){return FReply::Handled();}
FReply UTGQuestJournalWidget::NativeOnMouseWheel(const FGeometry&,const FPointerEvent&){return FReply::Handled();}
FReply UTGQuestJournalWidget::NativeOnMouseButtonDown(const FGeometry&,const FPointerEvent&){return FReply::Handled().SetUserFocus(TakeWidget());}

namespace
{
    class SQuestModalBlocker : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SQuestModalBlocker){} SLATE_ARGUMENT(TWeakObjectPtr<UTGQuestJournalWidget>,Journal) SLATE_END_ARGS()
        void Construct(const FArguments& Args){Journal=Args._Journal;SetCanTick(false);}
        virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D(1);}
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32 Layer,const FWidgetStyle&,bool) const override{return Layer;}
        FReply FocusJournal() const {auto* J=Journal.Get();return J?FReply::Handled().SetUserFocus(J->TakeWidget()):FReply::Handled();}
        virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&) override{return FocusJournal();}
        virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override{return FReply::Handled();}
        virtual FReply OnMouseButtonDoubleClick(const FGeometry&,const FPointerEvent&) override{return FocusJournal();}
        virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override{return FReply::Handled();}
        virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&) override{return FReply::Handled();}
        virtual FReply OnTouchStarted(const FGeometry&,const FPointerEvent&) override{return FocusJournal();}
        virtual FReply OnTouchEnded(const FGeometry&,const FPointerEvent&) override{return FReply::Handled();}
    private:TWeakObjectPtr<UTGQuestJournalWidget> Journal;
    };
}
TSharedRef<SWidget> UTGQuestModalBlocker::RebuildWidget()
{
    return SNew(SQuestModalBlocker).Journal(GetTypedOuter<UTGQuestJournalWidget>());
}

#undef LOCTEXT_NAMESPACE
