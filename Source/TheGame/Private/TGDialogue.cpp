#include "TGDialogue.h"

#include "TGRecruiter.h"
#include "TGQuest.h"
#include "TGExplorationHUDSubsystem.h"
#include "JRPGPrototype.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"

const FTGDialogueNode* UTGDialogueAsset::FindNode(FName NodeId) const
{
    return Nodes.FindByPredicate([NodeId](const FTGDialogueNode& Node) { return Node.NodeId == NodeId; });
}

bool UTGDialogueAsset::ValidateDialogue(FString& Error) const
{
    Error.Reset();
    if (EntryNodeId.IsNone() || !FindNode(EntryNodeId))
    { Error = TEXT("Entry node does not exist."); return false; }
    TSet<FName> Ids;
    for (const auto& Node : Nodes)
    {
        if (Node.NodeId.IsNone() || Ids.Contains(Node.NodeId) || Node.Line.IsEmpty())
        { Error = TEXT("Every node needs a unique non-empty ID and a line."); return false; }
        Ids.Add(Node.NodeId);
        for (const auto& Choice : Node.Choices)
        {
            if (Choice.Text.IsEmpty() || (Choice.Action == ETGDialogueAction::Continue
                && (Choice.NextNodeId.IsNone() || !FindNode(Choice.NextNodeId))))
            { Error = FString::Printf(TEXT("Invalid choice in node %s."), *Node.NodeId.ToString()); return false; }
            if (Choice.Action != ETGDialogueAction::Continue && Choice.Action != ETGDialogueAction::Close
                && Choice.Action != ETGDialogueAction::OpenRecruitment
                && Choice.Action != ETGDialogueAction::AcceptQuest && Choice.Action != ETGDialogueAction::TurnInQuest)
            { Error = TEXT("Unknown dialogue action."); return false; }
            if (((Choice.Action == ETGDialogueAction::AcceptQuest || Choice.Action == ETGDialogueAction::TurnInQuest
                    || Choice.QuestCondition != ETGDialogueQuestCondition::Always) && !Choice.Quest)
                || ((Choice.Action == ETGDialogueAction::AcceptQuest || Choice.Action == ETGDialogueAction::TurnInQuest)
                    && !Choice.NextNodeId.IsNone() && !FindNode(Choice.NextNodeId)))
            { Error = TEXT("Quest choices need a quest asset and valid optional next node."); return false; }
        }
    }
    return true;
}

void UTGDialogueChoiceWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (Btn_Choice) Btn_Choice->OnClicked.AddUniqueDynamic(this, &ThisClass::Clicked);
}

void UTGDialogueChoiceWidget::NativeDestruct()
{
    if (Btn_Choice) Btn_Choice->OnClicked.RemoveDynamic(this, &ThisClass::Clicked);
    Super::NativeDestruct();
}

void UTGDialogueChoiceWidget::Configure(UTGDialogueWidget* Owner, FName NodeId, int32 Index, const FText& Text)
{
    OwnerDialogue = Owner; SourceNodeId = NodeId; ChoiceIndex = Index;
    if (Text_Choice) Text_Choice->SetText(Text);
}

void UTGDialogueChoiceWidget::Clicked()
{
    // A button retained from an earlier node must never select a new node's answer by index.
    if (auto* Owner = OwnerDialogue.Get(); Owner && Owner->CurrentNodeId == SourceNodeId
        && GetParent() == Owner->Box_Choices)
        Owner->SelectChoice(ChoiceIndex);
}

UTGDialogueWidget::UTGDialogueWidget(const FObjectInitializer& Initializer) : Super(Initializer)
{ SetIsFocusable(true); }

void UTGDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    UpdateDialogueLayout(MyGeometry.GetLocalSize());
}

void UTGDialogueWidget::UpdateDialogueLayout(FVector2D Available)
{
    if (!DialogueWidth || !DialogueContentLimit || !SpeakerPlaqueSize || !Scroll_Content
        || !Text_Line || !Box_Choices || !Btn_Close || Available.X <= 0 || Available.Y <= 0) return;

    const auto* WindowSlot = Cast<UCanvasPanelSlot>(DialogueWidth->Slot);
    auto* ContentSlot = Cast<UOverlaySlot>(DialogueContentLimit->Slot);
    const auto* SealSlot = Cast<UCanvasPanelSlot>(Btn_Close->Slot);
    if (!WindowSlot || !ContentSlot || !SealSlot) return;

    FMargin ContentPadding = ContentSlot->GetPadding();
    const float ScrollbarSpace = Scroll_Content->GetScrollbarThickness().X
        + Scroll_Content->GetScrollbarPadding().GetTotalSpaceAlong<Orient_Horizontal>();
    // The scrollbar uses the right inset when visible, keeping the content centered.
    const float RightInset = ContentPadding.Left - (Scroll_Content->GetScrollOffsetOfEnd() > .5f ? ScrollbarSpace : 0.f);
    if (!FMath::IsNearlyEqual(ContentPadding.Right, RightInset))
    {
        ContentPadding.Right = RightInset;
        ContentSlot->SetPadding(ContentPadding);
    }
    if (Available.Equals(LastLayoutSize)) return;

    LastLayoutSize = Available;
    const FVector2D Position = WindowSlot->GetPosition();
    constexpr float MaxWidth = 760.f;
    constexpr float BottomMargin = 26.f;
    constexpr float AnswerHorizontalPadding = 54.f;

    // Keep room for the speaker on wide views and use the available width on narrow screens.
    const float RightMargin = FMath::Max(Position.X, (Available.X - 480.f) * .62f);
    const float Width = FMath::Clamp(Available.X - Position.X - RightMargin, 1.f, MaxWidth);
    const float HeightLimit = Available.Y - Position.Y - BottomMargin - ContentPadding.GetTotalSpaceAlong<Orient_Vertical>();
    DialogueWidth->SetWidthOverride(Width);
    DialogueContentLimit->SetMaxDesiredHeight(FMath::Max(1.f, HeightLimit));

    const float SealClearance = SealSlot->GetSize().X - SealSlot->GetPosition().X + 8.f;
    SpeakerPlaqueSize->SetMaxDesiredWidth(FMath::Clamp(Width - 2.f * SealClearance, 1.f, 520.f));

    const float ContentWidth = Width - 2.f * ContentPadding.Left;
    const auto* LineSlot = Cast<UVerticalBoxSlot>(Text_Line->Slot);
    const float LineIndent = LineSlot ? LineSlot->GetPadding().GetTotalSpaceAlong<Orient_Horizontal>() : 0.f;
    Text_Line->SetWrapTextAt(FMath::Max(1.f, ContentWidth - LineIndent));
    AnswerWrapWidth = FMath::Max(1.f, ContentWidth - AnswerHorizontalPadding);
    for (UWidget* Child : Box_Choices->GetAllChildren())
        if (auto* Row = Cast<UTGDialogueChoiceWidget>(Child); Row && Row->Text_Choice)
            Row->Text_Choice->SetWrapTextAt(AnswerWrapWidth);
}

bool UTGDialogueWidget::InitializeDialogue(UTGDialogueAsset* Data, ATGInteractionNPC* Recruiter)
{
    FString Error;
    if (!IsValid(Data) || !Data->ValidateDialogue(Error) || !ChoiceClass
        || !Text_Speaker || !Text_Line || !Box_Choices || !Btn_Close) return false;
    Dialogue = Data; SpeakerActor = Recruiter; CurrentNodeId = Data->EntryNodeId;
    if (!CanContinue()) return false;
    if(auto* Quests=GetGameInstance()->GetSubsystem<UTGQuestSubsystem>())
        Quests->OnQuestsChanged.AddUniqueDynamic(this,&ThisClass::HandleQuestsChanged);
    RefreshDialogue();
    return true;
}

bool UTGDialogueWidget::CanContinue() const
{
    auto* PC = GetOwningPlayer(); auto* Actor = SpeakerActor.Get();
    const auto* GI = PC ? PC->GetGameInstance<UJRPGPrototypeGameInstance>() : nullptr;
    return IsValid(Dialogue) && PC && PC->GetPawn() && IsValid(Actor)
        && Actor->GetWorld() == GetWorld() && Actor->IsInInteractionRange(PC->GetPawn())
        && !(GI && GI->IsInBattle());
}

FTGDialogueNode UTGDialogueWidget::GetCurrentNode() const
{
    const auto* Node = Dialogue ? Dialogue->FindNode(CurrentNodeId) : nullptr;
    return Node ? *Node : FTGDialogueNode();
}

void UTGDialogueWidget::RefreshDialogue_Implementation()
{
    const auto* Node = Dialogue ? Dialogue->FindNode(CurrentNodeId) : nullptr;
    if (!Node || !Box_Choices || !Text_Speaker || !Text_Line) return;
    const bool bNewNode = DisplayedNodeId != CurrentNodeId;
    DisplayedNodeId = CurrentNodeId;
    // Initial focus preserves keyboard input without hiding the beginning of a long line.
    if (Scroll_Content) Scroll_Content->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::NoScroll);
    Text_Speaker->SetText(Node->Speaker); Text_Line->SetText(Node->Line);
    Box_Choices->ClearChildren();
    for (int32 Index = 0; Index < Node->Choices.Num(); ++Index)
    {
        if(!IsChoiceVisible(Node->Choices[Index]))continue;
        auto* Row = CreateWidget<UTGDialogueChoiceWidget>(GetOwningPlayer(), ChoiceClass);
        if (!Row) continue;
        auto* RowSlot = Box_Choices->AddChildToVerticalBox(Row);
        RowSlot->SetPadding(FMargin(0, 4));
        Row->Configure(this, CurrentNodeId, Index, Node->Choices[Index].Text);
        if (AnswerWrapWidth > 0.f && Row->Text_Choice) Row->Text_Choice->SetWrapTextAt(AnswerWrapWidth);
        if (Row->Btn_Choice)
        {
            const auto* Recruiter=Cast<ATGRecruiter>(SpeakerActor.Get());
            Row->Btn_Choice->SetIsEnabled(Node->Choices[Index].Action != ETGDialogueAction::OpenRecruitment
                || (Recruiter && Recruiter->bTradingEnabled));
            if (Box_Choices->GetChildrenCount() == 1) Row->Btn_Choice->SetUserFocus(GetOwningPlayer());
        }
    }
    if (UWidget* Divider = GetWidgetFromName(TEXT("DialogueDivider")))
    {
        const bool bHasAnswers = Box_Choices->GetChildrenCount() > 0;
        Divider->SetVisibility(bHasAnswers ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        Box_Choices->SetVisibility(bHasAnswers ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Scroll_Content)
    {
        if (bNewNode) Scroll_Content->ScrollToStart();
        Scroll_Content->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
    }
}

bool UTGDialogueWidget::SelectChoice(int32 Index)
{
    auto* HUD = UTGExplorationHUDLibrary::GetPresenter(GetOwningPlayer());
    if (bSelectingChoice || !HUD || HUD->GetActiveMenu() != this || !CanContinue()) return false;
    const auto* Node = Dialogue->FindNode(CurrentNodeId);
    if (!Node || !Node->Choices.IsValidIndex(Index)) return false;
    const FTGDialogueChoice Choice = Node->Choices[Index];
    if(!IsChoiceVisible(Choice))return false;
    TGuardValue<bool> Selecting(bSelectingChoice, true);
    switch (Choice.Action)
    {
    case ETGDialogueAction::Continue:
        if (!Dialogue->FindNode(Choice.NextNodeId)) return false;
        CurrentNodeId = Choice.NextNodeId; RefreshDialogue(); return true;
    case ETGDialogueAction::Close:
        HUD->CloseMenu(); return true;
    case ETGDialogueAction::OpenRecruitment:
        return HUD->OpenRecruitment(SpeakerActor.Get());
    case ETGDialogueAction::AcceptQuest:
    case ETGDialogueAction::TurnInQuest:
        if(auto* Quests=GetGameInstance()->GetSubsystem<UTGQuestSubsystem>();Quests && Choice.Quest)
        {
            const bool bSuccess=Choice.Action==ETGDialogueAction::AcceptQuest
                ? Quests->TryAcceptQuest(Choice.Quest->QuestId,SpeakerActor.Get())
                : Quests->TryTurnInQuest(Choice.Quest->QuestId,SpeakerActor.Get());
            if(!bSuccess)return false;
            if(!Choice.NextNodeId.IsNone())CurrentNodeId=Choice.NextNodeId;
            RefreshDialogue();return true;
        }
        return false;
    default: return false;
    }
}

bool UTGDialogueWidget::IsChoiceVisible(const FTGDialogueChoice& Choice) const
{
    if(Choice.Action==ETGDialogueAction::OpenRecruitment && !Cast<ATGRecruiter>(SpeakerActor.Get()))return false;
    const auto* Quests=GetGameInstance()?GetGameInstance()->GetSubsystem<UTGQuestSubsystem>():nullptr;
    const auto Status=Quests && Choice.Quest ? Quests->GetQuestStatus(Choice.Quest->QuestId):ETGQuestStatus::Unavailable;
    if(Choice.QuestCondition!=ETGDialogueQuestCondition::Always)
    {
        const auto Required=Choice.QuestCondition==ETGDialogueQuestCondition::Available?ETGQuestStatus::Available
            :Choice.QuestCondition==ETGDialogueQuestCondition::Active?ETGQuestStatus::Active
            :Choice.QuestCondition==ETGDialogueQuestCondition::ReadyToTurnIn?ETGQuestStatus::ReadyToTurnIn:ETGQuestStatus::Completed;
        if(Status!=Required)return false;
    }
    if(Choice.Action==ETGDialogueAction::AcceptQuest || Choice.Action==ETGDialogueAction::TurnInQuest)
    {
        if(!Choice.Quest || !SpeakerActor.IsValid() || !SpeakerActor->QuestOffers.Contains(Choice.Quest))return false;
        return Status==(Choice.Action==ETGDialogueAction::AcceptQuest?ETGQuestStatus::Available:ETGQuestStatus::ReadyToTurnIn);
    }
    return true;
}
TArray<int32> UTGDialogueWidget::GetVisibleChoiceIndices() const
{
    TArray<int32> Indices;
    if(const auto* Node=Dialogue?Dialogue->FindNode(CurrentNodeId):nullptr)
        for(int32 I=0;I<Node->Choices.Num();++I)if(IsChoiceVisible(Node->Choices[I]))Indices.Add(I);
    return Indices;
}
void UTGDialogueWidget::HandleQuestsChanged() { if(CanContinue())RefreshDialogue(); }
void UTGDialogueWidget::NativeDestruct()
{
    if(auto* Quests=GetGameInstance()?GetGameInstance()->GetSubsystem<UTGQuestSubsystem>():nullptr)
        Quests->OnQuestsChanged.RemoveDynamic(this,&ThisClass::HandleQuestsChanged);
    Super::NativeDestruct();
}
