#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "QuestJournal/TGQuestJournalWidgets.h"
#include "TGQuestJournalPreview.generated.h"

/** Explicit opt-in demonstration source. Never used by production OpenJournal. */
UCLASS(BlueprintType)
class THEGAME_API UTGQuestJournalDemoData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TArray<FQuestJournalEntryViewData> Entries;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FName SelectedId;
};

UCLASS()
class THEGAME_API UTGQuestJournalPreviewHUD : public UUserWidget
{
    GENERATED_BODY()
};

UCLASS()
class THEGAME_API ATGQuestJournalPreviewActor : public AActor
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TObjectPtr<UTGQuestJournalDemoData> DemoData;
    UPROPERTY(BlueprintReadOnly) int32 BackgroundClicks=0;
    UPROPERTY(BlueprintReadOnly) int32 SelectionEvents=0;
    UPROPERTY(BlueprintReadOnly) int32 CheckboxEvents=0;
    UPROPERTY(BlueprintReadOnly) int32 CloseEvents=0;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UUserWidget> PreviewHUD;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UFUNCTION() void JournalOpened(UTGQuestJournalWidget* Journal);
    UFUNCTION() void BackgroundClicked();
    UFUNCTION() void Selected(FName Id);
    UFUNCTION() void Checked(bool bChecked);
    UFUNCTION() void Closed();
};

UCLASS()
class THEGAME_API ATGQuestJournalPreviewGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATGQuestJournalPreviewGameMode();
};
