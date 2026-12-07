#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Tickable.h"
#include "TGModalInputState.h"
#include "TGSaveMenu.generated.h"

class UButton;
class UTextBlock;
class UBorder;
class UInputComponent;
class UImage;
class UTGSettingsWidget;

UCLASS()
class THEGAME_API UTGDefeatMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Refresh();
    void SetMessage(const FText& Message);
    void FocusAction();
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;
    UPROPERTY(Transient) TObjectPtr<UButton> LatestButton;
    UPROPERTY(Transient) TObjectPtr<UButton> ChooseButton;
    UPROPERTY(Transient) TObjectPtr<UButton> MainMenuButton;
    UFUNCTION() void LoadLatest();
    UFUNCTION() void ChooseSave();
    UFUNCTION() void MainMenu();
};

UCLASS(Abstract, Blueprintable)
class THEGAME_API UTGSaveMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGSaveMenuWidget(const FObjectInitializer& Initializer);
    void Configure(bool bOnlyLoad);
    UFUNCTION(BlueprintCallable, Category="Save Menu") void SelectSlot(int32 Index);
    UFUNCTION(BlueprintCallable, Category="Save Menu") void RefreshSlots();
    void SetMessage(FText Message);
    void FocusSettingsButton();
    UPROPERTY(BlueprintReadOnly) int32 SelectedIndex=0;
    UPROPERTY(BlueprintReadOnly) bool bLoadOnly=false;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Title;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Message;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Slot1;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Slot2;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Slot3;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Quick;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Slot1;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Slot2;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Slot3;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Quick;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Save;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Load;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Close;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_MainMenu;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UBorder> ConfirmPanel;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Confirm;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Confirm;
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UButton> Btn_Cancel;
protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
private:
    enum class EConfirm : uint8 { None, Overwrite, Load, MainMenu };
    EConfirm Confirmation=EConfirm::None;
    FName ConfirmedSlot;
    float LastViewportWidth=0.f;
    FVector2D MainPaperSize=FVector2D::ZeroVector;
    FVector2D ConfirmPaperSize=FVector2D::ZeroVector;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Paper_Main;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Paper_Confirm;
    UPROPERTY(Transient) TObjectPtr<UButton> SettingsButton;
    void UpdateWindowFit(float ViewportWidth);
    void ConfigureActionRows();
    FName SelectedSlot() const;
    void Ask(EConfirm Mode,FText Text);
    UFUNCTION() void Slot1(){SelectSlot(0);}
    UFUNCTION() void Slot2(){SelectSlot(1);}
    UFUNCTION() void Slot3(){SelectSlot(2);}
    UFUNCTION() void Quick(){SelectSlot(3);}
    UFUNCTION() void Save();
    UFUNCTION() void Load();
    UFUNCTION() void Close();
    UFUNCTION() void MainMenu();
    UFUNCTION() void OpenSettings();
    UFUNCTION() void Confirm();
    UFUNCTION() void Cancel();
};

UCLASS(Abstract, Blueprintable)
class THEGAME_API UTGSaveStatusWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly,meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Message;
};

UCLASS()
class THEGAME_API UTGSaveMenuPresenter : public ULocalPlayerSubsystem,public FTickableGameObject
{
    GENERATED_BODY()
public:
    UTGSaveMenuPresenter();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void PlayerControllerChanged(APlayerController* NewController) override;
    UFUNCTION(BlueprintCallable,Category="Save Menu") bool OpenMenu(bool bLoadOnly=false);
    UFUNCTION(BlueprintCallable,Category="Save Menu") void CloseMenu(bool bImmediate=false);
    UFUNCTION(BlueprintPure,Category="Save Menu") bool IsMenuOpen() const {return Menu!=nullptr;}
    bool IsLoadOnly() const;
    void OpenSettings();
    UFUNCTION(BlueprintPure,Category="Save Menu") UTGSaveMenuWidget* GetMenu() const {return Menu;}
    void ShowDefeat();
    void ReturnToMainMenu();
    UFUNCTION(BlueprintCallable,Category="Save Menu") void QuickSave();
    UFUNCTION(BlueprintCallable,Category="Save Menu") void QuickLoad();
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override {return !IsTemplate() && (Menu || Status);}
    virtual bool IsTickableWhenPaused() const override {return true;}
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override {return GetWorld();}
private:
    UPROPERTY() TSoftClassPtr<UTGSaveMenuWidget> MenuClass;
    UPROPERTY() TSoftClassPtr<UTGSaveStatusWidget> StatusClass;
    UPROPERTY(Transient) TObjectPtr<UTGSaveMenuWidget> Menu;
    UPROPERTY(Transient) TObjectPtr<UTGSettingsWidget> SettingsMenu;
    UPROPERTY(Transient) TObjectPtr<UTGDefeatMenuWidget> DefeatMenu;
    UPROPERTY(Transient) TObjectPtr<UTGSaveStatusWidget> Status;
    UPROPERTY(Transient) TObjectPtr<UInputComponent> ShortcutInput;
    TWeakObjectPtr<APlayerController> BoundController;
    TWeakObjectPtr<UWorld> MenuWorld;
    FTGModalInputState InputState;
    FTGModalInputState DefeatInputState;
    FTimerHandle RestoreTimer;
    bool bPausedByUs=false;
    float StatusSeconds=0;
    void AttachShortcuts(APlayerController* Controller);
    void DetachShortcuts();
    void RestoreInput();
    void CloseSettings();
    void CloseDefeat();
    void WorldTearDown(UWorld* World);
    void Escape();
    UFUNCTION() void OperationFinished(bool bSuccess,FText Message);
};

UCLASS()
class THEGAME_API UTGSaveMenuLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure,Category="Save Menu") static UTGSaveMenuPresenter* GetPresenter(APlayerController* PC);
    UFUNCTION(BlueprintCallable,Category="Save Menu") static bool OpenSaveLoadMenu(APlayerController* PC,bool bLoadOnly=false);
};
