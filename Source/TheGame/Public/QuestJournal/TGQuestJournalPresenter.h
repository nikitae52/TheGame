#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "QuestJournal/TGQuestJournalWidgets.h"
#include "TGQuestJournalPresenter.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQuestJournalOpened,UTGQuestJournalWidget*,Journal);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQuestJournalClosed);

/** Specific presentation owner. Reuses the existing viewport input policy and tactical InUI state. */
UCLASS()
class THEGAME_API UTGQuestJournalPresenter : public ULocalPlayerSubsystem
{
    GENERATED_BODY()
public:
    UTGQuestJournalPresenter();
    void BindLauncher(class UButton* Button);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") UTGQuestJournalWidget* OpenJournal();
    UFUNCTION(BlueprintCallable, Category="Quest Journal") void CloseJournal();
    UFUNCTION(BlueprintPure, Category="Quest Journal") bool IsJournalOpen() const {return Journal!=nullptr;}
    UFUNCTION(BlueprintPure, Category="Quest Journal") UTGQuestJournalWidget* GetJournal() const {return Journal;}
    UPROPERTY(BlueprintAssignable, Category="Quest Journal") FQuestJournalOpened OnJournalOpened;
    UPROPERTY(BlueprintAssignable, Category="Quest Journal") FQuestJournalClosed OnJournalClosed;
    virtual void Deinitialize() override;
    virtual void PlayerControllerChanged(APlayerController* NewController) override;
private:
    UPROPERTY() TSubclassOf<UTGQuestJournalWidget> JournalClass;
    UPROPERTY(Transient) TObjectPtr<UTGQuestJournalWidget> Journal;
    TWeakObjectPtr<APlayerController> SavedController;
    TWeakObjectPtr<UWorld> SavedWorld;
    TWeakPtr<SWidget> SavedFocus;
    FString SavedMode;
    bool bSavedCursor=false,bSavedClick=false,bSavedHover=false,bSavedIgnore=false,bSavedHideCursor=false;
    bool bClosing=false,bInputLocked=false;
    int32 SavedActionState=0;
    EMouseCaptureMode SavedCapture=EMouseCaptureMode::NoCapture;
    EMouseLockMode SavedLock=EMouseLockMode::DoNotLock;
    FTimerHandle RestoreTimer;
    UFUNCTION() void HandleCloseRequested();
    UFUNCTION() void HandleOpenRequested();
    void RestoreInput();
};

UCLASS()
class THEGAME_API UTGQuestJournalLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Quest Journal",meta=(DefaultToSelf="OpenWorldUI")) static void BindOpenWorldJournalButton(UUserWidget* OpenWorldUI);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") static UTGQuestJournalWidget* OpenJournal(APlayerController* PlayerController);
    UFUNCTION(BlueprintCallable, Category="Quest Journal") static void CloseJournal(APlayerController* PlayerController);
    UFUNCTION(BlueprintPure, Category="Quest Journal") static bool IsJournalOpen(APlayerController* PlayerController);
    UFUNCTION(BlueprintPure, Category="Quest Journal") static UTGQuestJournalPresenter* GetPresenter(APlayerController* PlayerController);
};
