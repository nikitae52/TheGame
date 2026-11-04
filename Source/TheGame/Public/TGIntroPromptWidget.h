#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGIntroPromptWidget.generated.h"

class UFont;
class UTextBlock;

// Native UMG content, hosted by WBP_IntroPrompt. Slate caches glyphs at the actual DPI.
UCLASS()
class THEGAME_API UTGIntroPromptWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGIntroPromptWidget(const FObjectInitializer& ObjectInitializer);
    void ConfigureMenu();
    void SetPromptState(float Time, float FadeOpacity, bool bVisible);
protected:
    virtual void NativeOnInitialized() override;
    UPROPERTY(EditDefaultsOnly, Category="Intro|Typography") TObjectPtr<UFont> PromptFont;
    UPROPERTY(EditDefaultsOnly, Category="Intro|Typography", meta=(ClampMin="16",ClampMax="64")) int32 FontSize=28;
private:
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
};
