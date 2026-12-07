#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGMainMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UCanvasPanel;
class UFont;
class UTGMainMenuWidget;
class UTGSettingsWidget;

UCLASS()
class THEGAME_API UTGFantasyMenuButton : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(UTGMainMenuWidget* InMenu,int32 InIndex,const FText& Caption,UFont* Font);
    void SetSelected(bool bSelected);
    void SetTypographyScale(float Scale);
    UButton* GetButton() const { return Button; }
protected:
    virtual void NativeOnInitialized() override;
private:
    UFUNCTION() void Hovered();
    UFUNCTION() void Clicked();
    UFUNCTION() void Pressed();
    UFUNCTION() void Released();
    UPROPERTY(Transient) TObjectPtr<UButton> Button;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Label;
    UPROPERTY(Transient) TObjectPtr<UTGMainMenuWidget> Menu;
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Frames;
    int32 Index=0;
    bool bActive=false;
};

UCLASS()
class THEGAME_API UTGMainMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGMainMenuWidget(const FObjectInitializer& ObjectInitializer);
    void Select(int32 Index,bool bFocus=true);
    void Activate(int32 Index);
    bool HandleKey(FKey Key);
    int32 GetSelectedIndex() const { return SelectedIndex; }
    bool IsDialogOpen() const { return bDialogOpen || SettingsMenu != nullptr; }
    void FocusSelection();
protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& Geometry,float DeltaTime) override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
private:
    UFUNCTION() void CloseDialog();
    void OpenSettings();
    void CloseSettings();
    void ShowDialog(int32 Index);
    void UpdateLayout();
    void TickReview(float DeltaTime);
    UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Root;
    UPROPERTY(Transient) TArray<TObjectPtr<UTGFantasyMenuButton>> Buttons;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Dialog;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> DialogText;
    UPROPERTY(Transient) TObjectPtr<UButton> BackButton;
    UPROPERTY(Transient) TObjectPtr<UTGSettingsWidget> SettingsMenu;
    UPROPERTY() TObjectPtr<UFont> MenuFont;
    int32 SelectedIndex=0;
    bool bDialogOpen=false;
    FVector2D LastSize=FVector2D::ZeroVector;
    float LastDPI=0;
    bool bInitialFocus=false;
    float ReviewTime=0;
    int32 ReviewStep=0;
    bool bReviewPassed=true;
};
