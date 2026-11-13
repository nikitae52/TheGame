#pragma once

#include "CoreMinimal.h"
#include "Components/ScrollBox.h"
#include "Components/Widget.h"
#include "TGQuestJournalScroll.generated.h"

class SScrollBar;

/** Reusable real Slate scrollbar with arrow buttons and an undistorted three-stripe grip. */
UCLASS()
class THEGAME_API UTGQuestScrollBar : public UWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") TObjectPtr<UTexture2D> ArrowTexture;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") TObjectPtr<UTexture2D> TrackTexture;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") TObjectPtr<UTexture2D> ThumbTexture;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") float BarWidth = 44.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scroll") float ArrowStep = 61.f;
    TSharedPtr<SScrollBar> GetSlateBar();
    void SetTarget(UScrollBox* Target);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) FScrollBarStyle BarStyle;
    UPROPERTY(Transient) FButtonStyle ArrowStyle;
    UPROPERTY(Transient) FSlateBrush ArrowBrush;
    UPROPERTY(Transient) FSlateBrush TrackBrush;
    TSharedPtr<SScrollBar> Bar;
    TSharedPtr<SWidget> BarRoot;
    TWeakObjectPtr<UScrollBox> TargetBox;
    FReply Step(float Direction);
};

/** UMG-editable ScrollBox whose real SScrollBox uses the linked external scrollbar. */
UCLASS()
class THEGAME_API UTGQuestScrollBox : public UScrollBox
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest Journal") TObjectPtr<UTGQuestScrollBar> ExternalBar;
    virtual void SynchronizeProperties() override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    FScrollBoxStyle JournalScrollStyle;
};
