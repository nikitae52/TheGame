#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TGModalInputState.h"
#include "Tickable.h"
#include "TGExplorationHUDSubsystem.generated.h"

class APlayerController;
class UButton;
class UInputComponent;
class UUserWidget;

/** Owns presentation instances for the current exploration world, never army/economy data. */
UCLASS()
class THEGAME_API UTGExplorationHUDSubsystem : public ULocalPlayerSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    UTGExplorationHUDSubsystem();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void PlayerControllerChanged(APlayerController* NewController) override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override;

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    bool ShowHUD(APlayerController* PlayerController);

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    void HideHUD();

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    void ToggleArmyPanel();

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    void SetPointerHeld(bool bHeld);
    /** Reconcile the held key after camera policy or modal input restoration. */
    void SynchronizePointerMode();

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    void ToggleSpellbook();

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    void ToggleMap();

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    bool OpenRecruitment(AActor* Recruiter);

    UFUNCTION(BlueprintCallable, Category="Exploration|Dialogue")
    bool OpenDialogue(class ATGInteractionNPC* Recruiter);

    UFUNCTION(BlueprintCallable, Category="Exploration|Treasure")
    bool DigForTreasure();
    UFUNCTION(BlueprintPure, Category="Exploration|Treasure")
    bool CanUseDigButton() const;
    UPROPERTY(BlueprintReadOnly, Category="Exploration|Treasure") bool bTreasureNearby = false;
    UPROPERTY(BlueprintReadOnly, Category="Exploration|Treasure") bool bCanDigTreasure = false;

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    void CloseMenu();

    void CloseMenuForTravel();

    UFUNCTION(BlueprintPure, Category="Exploration|HUD")
    UUserWidget* GetActiveMenu() const { return ActiveMenu; }
    UFUNCTION(BlueprintPure, Category="Exploration|HUD")
    class UTGRecruitmentShopPresenter* GetShopPresenter() const { return ShopPresenter; }

    UFUNCTION(BlueprintPure, Category="Exploration|HUD")
    UUserWidget* GetOpenWorldHUD() const { return OpenWorldHUD; }

    UFUNCTION(BlueprintPure, Category="Exploration|HUD")
    UUserWidget* GetArmyPanel() const { return ArmyPanel; }

    UPROPERTY(BlueprintReadOnly, Category="Exploration|HUD")
    bool bHUDShown = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|HUD")
    bool bArmyPanelVisible = false;

    UPROPERTY(BlueprintReadOnly, Category="Exploration|HUD")
    bool bPointerFreed = false;

    /** Called after the existing controller has applied its camera/input mode. */
    void ResetPointerMode(APlayerController* PlayerController);

private:
    UPROPERTY() TSubclassOf<UUserWidget> OpenWorldHUDClass;
    UPROPERTY() TSubclassOf<UUserWidget> ArmyPanelClass;
    UPROPERTY() TSubclassOf<UUserWidget> SpellbookClass;
    UPROPERTY() TSubclassOf<UUserWidget> RecruitmentClass;
    UPROPERTY() TSoftClassPtr<class UTGTreasureFoundWidget> TreasureFoundClass;
    UPROPERTY(Transient) TObjectPtr<UButton> DigButton;
    UPROPERTY(Transient) TObjectPtr<UButton> MapButton;
    UPROPERTY(Transient) TObjectPtr<UInputComponent> MapInput;
    UPROPERTY() TObjectPtr<class UTexture2D> EmptyArmyPortrait;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> OpenWorldHUD;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> ArmyPanel;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> ActiveMenu;
    UPROPERTY(Transient) TObjectPtr<class UTGExplorationMenuHost> MenuHost;
    UPROPERTY(Transient) TObjectPtr<class UTGRecruitmentShopPresenter> ShopPresenter;
    FTGModalInputState MenuInput;
    FTimerHandle MenuRestoreTimer;
    TWeakObjectPtr<APlayerController> OwnerController;
    bool bOwnsPointerLookLock = false;
    bool bPreserveDialogueCamera = false;

    bool CanUseHUDKeys() const;
    void RefreshTreasureIndicators();
    UFUNCTION() void HandleDigClicked();
    double NextTreasureRefresh = 0;
    bool ApplyArmyPanelVisibility();
    void ReleasePointerLookLock();
    void OnWorldBeginTearDown(UWorld* World);
    bool OpenMenu(TSubclassOf<UUserWidget> Class,FName CloseButton);
    void RestoreMenuInput();
    UFUNCTION() void RefreshHeroStatePresentation();
    TWeakObjectPtr<class UTGHeroStateSubsystem> ObservedHeroState;
    TWeakObjectPtr<class UTGQuestSubsystem> ObservedQuests;
};

UCLASS()
class THEGAME_API UTGExplorationHUDLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="Exploration|HUD")
    static UTGExplorationHUDSubsystem* GetPresenter(APlayerController* PlayerController);

    UFUNCTION(BlueprintPure, Category="Spellbook")
    static TMap<FName, TSubclassOf<class UTGSpell>> GetSpellbookCatalog(APlayerController* PlayerController);

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    static void ToggleArmyPanel(APlayerController* PlayerController);

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    static void ResetPointerMode(APlayerController* PlayerController);

    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    static bool OpenRecruitment(APlayerController* PlayerController,AActor* Recruiter);

    /** E is reserved for nearby interaction in third person; top-down uses RMB. */
    UFUNCTION(BlueprintCallable, Category="Exploration|HUD")
    static bool OpenRecruitmentFromKeyboard(APlayerController* PlayerController,AActor* Recruiter);
};
