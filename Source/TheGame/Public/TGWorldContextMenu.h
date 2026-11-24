#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGWorldContextMenu.generated.h"

class UButton;
class UCanvasPanelSlot;

/** Small action popup with a transparent, click-consuming backdrop. */
UCLASS()
class THEGAME_API UTGWorldContextMenu : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGWorldContextMenu(const FObjectInitializer& Initializer);
    void Configure(bool bEnemy, FVector2D InScreenPosition);
    FSimpleMulticastDelegate OnActionChosen;
    FSimpleMulticastDelegate OnCloseRequested;

    UFUNCTION(BlueprintCallable, BlueprintNativeEvent) void ChooseAction();
    virtual void ChooseAction_Implementation();
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent) void RequestClose();
    virtual void RequestClose_Implementation();
    UFUNCTION(BlueprintPure, BlueprintNativeEvent) UButton* GetActionButton() const;
    virtual UButton* GetActionButton_Implementation() const;
    UFUNCTION(BlueprintPure, BlueprintNativeEvent) FText GetActionText() const;
    virtual FText GetActionText_Implementation() const;
    UPROPERTY(BlueprintReadOnly) bool bAttackAction = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Context Menu") bool bDesignerMenu = false;
    UPROPERTY(BlueprintReadOnly, Category="Context Menu") FVector2D ScreenPosition = FVector2D::ZeroVector;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
    UPROPERTY(Transient) TObjectPtr<UButton> ActionButton;
    UPROPERTY(Transient) TObjectPtr<UCanvasPanelSlot> PopupSlot;
};
