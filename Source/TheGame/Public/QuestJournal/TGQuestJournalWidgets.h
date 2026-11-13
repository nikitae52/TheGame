#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "TGQuestJournalWidgets.generated.h"

class UButton;
class UCheckBox;
class UImage;
class UTextBlock;
class UVerticalBox;
class UTGQuestScrollBox;
class UTGQuestScrollBar;

USTRUCT(BlueprintType)
struct THEGAME_API FQuestJournalObjectiveViewData
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Text;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCompleted = false;
};

/** Presentation data only. No quest progression, conditions, rewards or persistence. */
USTRUCT(BlueprintType)
struct THEGAME_API FQuestJournalEntryViewData
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName QuestId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Title;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCompleted = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FQuestJournalObjectiveViewData> Objectives;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText RewardText;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQuestJournalSelected, FName, QuestId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQuestJournalCompletedFilter, bool, bChecked);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQuestJournalCloseRequested);

UCLASS()
class THEGAME_API UTGQuestJournalRow : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintAssignable, Category="Quest Journal") FQuestJournalSelected OnSelected;
    UPROPERTY(BlueprintReadOnly, Category="Quest Journal") FName QuestId;
    UFUNCTION(BlueprintCallable, Category="Quest Journal") void SetRowData(const FQuestJournalEntryViewData& Data);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") void SetSelected(bool bSelected);
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UButton> Btn_Select;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Title;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UImage> Image_Status;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UImage> Image_Selection;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UImage> Image_Focus;
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& Event) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& Event) override;
    UFUNCTION() void Clicked();
};

UCLASS()
class THEGAME_API UTGQuestJournalWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGQuestJournalWidget(const FObjectInitializer& Initializer);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") void SetQuestEntries(const TArray<FQuestJournalEntryViewData>& Entries);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") bool SetSelectedQuestId(FName QuestId);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") bool SetQuestDetails(FName QuestId, const TArray<FQuestJournalObjectiveViewData>& Objectives, FText Description, FText RewardText);
    /** Never emits OnShowCompletedChanged. Does not filter or modify the supplied entries. */
    UFUNCTION(BlueprintCallable, Category="Quest Journal") void SetShowCompletedChecked(bool bChecked);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") void RequestClose();
    UPROPERTY(BlueprintAssignable, Category="Quest Journal") FQuestJournalSelected OnQuestSelected;
    UPROPERTY(BlueprintAssignable, Category="Quest Journal") FQuestJournalCompletedFilter OnShowCompletedChanged;
    UPROPERTY(BlueprintAssignable, Category="Quest Journal") FQuestJournalCloseRequested OnCloseRequested;
    UPROPERTY(BlueprintReadOnly, Category="Quest Journal") TArray<FQuestJournalEntryViewData> QuestEntries;
    UPROPERTY(BlueprintReadOnly, Category="Quest Journal") FName SelectedQuestId;
    UPROPERTY(EditDefaultsOnly, Category="Quest Journal") TSubclassOf<UTGQuestJournalRow> RowClass;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTGQuestScrollBox> Scroll_QuestList;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTGQuestScrollBox> Scroll_Details;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UCheckBox> Check_ShowCompleted;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UButton> Btn_Close;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_EmptyList;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_EmptyDetails;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UVerticalBox> Details_Content;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Objectives;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Description;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Reward;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<UTextBlock> Heading_Reward;

    const TArray<TObjectPtr<UTGQuestJournalRow>>& GetRows() const { return Rows; }
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    UFUNCTION() void RowSelected(FName Id);
    UFUNCTION() void CheckChanged(bool bChecked);
private:
    UPROPERTY(Transient) TArray<TObjectPtr<UTGQuestJournalRow>> Rows;
    bool bUpdatingCheckbox = false;
    void RefreshDetails();
};

/** Fully transparent hit-testable surface. Handles pointer events instead of relying on an Image. */
UCLASS()
class THEGAME_API UTGQuestModalBlocker : public UWidget
{
    GENERATED_BODY()
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};
