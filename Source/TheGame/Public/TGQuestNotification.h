#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Tickable.h"
#include "TGQuest.h"
#include "TGQuestNotification.generated.h"

/** Appearance lives entirely in the child Widget Blueprint Designer. */
UCLASS(Abstract, Blueprintable)
class THEGAME_API UTGQuestNotificationWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGQuestNotificationWidget(const FObjectInitializer& Initializer);
    UFUNCTION(BlueprintCallable, Category="Quest Notification") void SetNotification(const FTGQuestNotification& Notification);
    UFUNCTION(BlueprintNativeEvent, Category="Quest Notification") void RefreshNotification();
    UPROPERTY(BlueprintReadOnly, Category="Quest Notification") FTGQuestNotification Data;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Quest Notification", meta=(ClampMin="1")) float DisplayDuration = 5.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Quest Notification", meta=(ClampMin="0")) float FadeInDuration = .25f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Quest Notification", meta=(ClampMin="0")) float FadeOutDuration = .5f;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<class UTextBlock> Text_Status;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<class UTextBlock> Text_Title;
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget)) TObjectPtr<class UTextBlock> Text_Detail;

protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

    UPROPERTY(EditDefaultsOnly, Category="Quest Notification|Text") FText ReadyStatus;
    UPROPERTY(EditDefaultsOnly, Category="Quest Notification|Text") FText CompletedStatus;
    UPROPERTY(EditDefaultsOnly, Category="Quest Notification|Text") FText TurnInHint;
    UPROPERTY(EditDefaultsOnly, Category="Quest Notification|Text") FText GoldRewardFormat;

private:
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class USizeBox> NoticeWidth;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class UImage> Image_Frame;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class UImage> Image_Ready;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class UImage> Image_Completed;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class UImage> Image_Coins;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class UHorizontalBox> NoticeBody;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<class UHorizontalBox> DetailRow;
    float CurrentWidth = 0.f;
    FVector2D FrameSize = FVector2D::ZeroVector;

    void UpdateTextWrap() const;
};

/** Non-modal UI owner. Time advances only while the notification is actually shown. */
UCLASS()
class THEGAME_API UTGQuestNotificationPresenter : public ULocalPlayerSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    UTGQuestNotificationPresenter();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void PlayerControllerChanged(APlayerController* NewController) override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
    UFUNCTION(BlueprintPure, Category="Quest Notification") UTGQuestNotificationWidget* GetNotificationWidget() const { return Widget; }
    UPROPERTY(BlueprintReadOnly, Category="Quest Notification") float VisibleSeconds = 0.f;
private:
    UPROPERTY() TSoftClassPtr<UTGQuestNotificationWidget> WidgetClass;
    UPROPERTY(Transient) TObjectPtr<UTGQuestNotificationWidget> Widget;
    FTGQuestNotification ActiveNotification;
    bool CanPresent(APlayerController* PC) const;
    void ReleaseWidget(bool bRequeue);
    void OnWorldTearDown(UWorld* World);
};
