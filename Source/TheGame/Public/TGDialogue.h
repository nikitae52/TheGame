#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Blueprint/UserWidget.h"
#include "TGDialogue.generated.h"

class ATGRecruiter;
class ATGInteractionNPC;
class UTGQuestDefinition;
class UButton;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UTGDialogueWidget;

UENUM(BlueprintType)
enum class ETGDialogueAction : uint8
{
    Continue,
    Close,
    OpenRecruitment,
    AcceptQuest,
    TurnInQuest
};

UENUM(BlueprintType)
enum class ETGDialogueQuestCondition : uint8 { Always, Available, Active, ReadyToTurnIn, Completed };

USTRUCT(BlueprintType)
struct THEGAME_API FTGDialogueChoice
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Text;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ETGDialogueAction Action = ETGDialogueAction::Continue;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName NextNodeId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UTGQuestDefinition> Quest;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ETGDialogueQuestCondition QuestCondition = ETGDialogueQuestCondition::Always;
};

USTRUCT(BlueprintType)
struct THEGAME_API FTGDialogueNode
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName NodeId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Speaker;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText Line;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FTGDialogueChoice> Choices;
};

/** Authored dialogue graph. No progress, rewards or save-game state is stored in this asset. */
UCLASS(BlueprintType)
class THEGAME_API UTGDialogueAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") FName EntryNodeId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") TArray<FTGDialogueNode> Nodes;
    UFUNCTION(BlueprintPure, Category="Dialogue") bool ValidateDialogue(FString& Error) const;
    const FTGDialogueNode* FindNode(FName NodeId) const;
};

/** The complete appearance of each dynamically created answer lives in its Widget Blueprint. */
UCLASS(Abstract, Blueprintable)
class THEGAME_API UTGDialogueChoiceWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UButton> Btn_Choice;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Choice;
    void Configure(UTGDialogueWidget* Dialogue, FName NodeId, int32 Index, const FText& Text);
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
private:
    TWeakObjectPtr<UTGDialogueWidget> OwnerDialogue;
    FName SourceNodeId;
    int32 ChoiceIndex = INDEX_NONE;
    UFUNCTION() void Clicked();
};

UCLASS(Abstract, Blueprintable)
class THEGAME_API UTGDialogueWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGDialogueWidget(const FObjectInitializer& Initializer);
    UFUNCTION(BlueprintCallable, Category="Dialogue") bool InitializeDialogue(UTGDialogueAsset* Data, ATGInteractionNPC* Recruiter);
    UFUNCTION(BlueprintCallable, Category="Dialogue") bool SelectChoice(int32 ChoiceIndex);
    UFUNCTION(BlueprintPure, Category="Dialogue") FTGDialogueNode GetCurrentNode() const;
    UFUNCTION(BlueprintPure, Category="Dialogue") bool CanContinue() const;
    UFUNCTION(BlueprintPure, Category="Dialogue") TArray<int32> GetVisibleChoiceIndices() const;
    UFUNCTION(BlueprintNativeEvent, Category="Dialogue") void RefreshDialogue();
    UPROPERTY(BlueprintReadOnly, Category="Dialogue") TObjectPtr<UTGDialogueAsset> Dialogue;
    UPROPERTY(BlueprintReadOnly, Category="Dialogue") FName CurrentNodeId;
    UPROPERTY(BlueprintReadOnly, Category="Dialogue") TWeakObjectPtr<ATGInteractionNPC> SpeakerActor;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dialogue") TSubclassOf<UTGDialogueChoiceWidget> ChoiceClass;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Speaker;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Line;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UVerticalBox> Box_Choices;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UButton> Btn_Close;
private:
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<USizeBox> DialogueWidth;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<USizeBox> DialogueContentLimit;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<USizeBox> SpeakerPlaqueSize;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UScrollBox> Scroll_Content;

    FName DisplayedNodeId;
    FVector2D LastLayoutSize = FVector2D::ZeroVector;
    float AnswerWrapWidth = 0.f;
    bool bSelectingChoice = false;
    void UpdateDialogueLayout(FVector2D Available);
    bool IsChoiceVisible(const FTGDialogueChoice& Choice) const;
    UFUNCTION() void HandleQuestsChanged();
protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeDestruct() override;
};
