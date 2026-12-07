#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "TGIntroScreen.generated.h"

class UTGIntroPromptWidget;
class UTGMainMenuWidget;

UCLASS()
class THEGAME_API ATGIntroHUD : public AHUD
{
    GENERATED_BODY()
public:
    ATGIntroHUD();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void DrawHUD() override;
    void Accept();
    bool HandleMenuKey(FKey Key);
    bool IsMenu() const { return bMenu; }
private:
    UPROPERTY() TObjectPtr<UMaterialInterface> Illustration;
    UPROPERTY() TObjectPtr<UMaterialInterface> MenuIllustration;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Animated;
    UPROPERTY() TObjectPtr<UTexture2D> Snow;
    UPROPERTY() TObjectPtr<UFont> Lettering;
    UPROPERTY() TSoftClassPtr<UTGIntroPromptWidget> PromptWidgetClass;
    UPROPERTY(Transient) TObjectPtr<UTGIntroPromptWidget> PromptWidget;
    UPROPERTY(Transient) TObjectPtr<UTGMainMenuWidget> MenuWidget;
    double StartTime = 0;
    float FadeStart = -1;
    FTimerHandle TravelTimer;
    bool bMenu = false, bCaptured = false, bTested = false;
    int32 ReviewFrame = 0;
    int32 RecordingFrame = 0;
    bool bTextFadeCaptured = false;
    void Label(const FString& Text, float X, float Y, float Size, float Alpha = 1);
};

UCLASS()
class THEGAME_API ATGIntroController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
};

UCLASS()
class THEGAME_API ATGIntroGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATGIntroGameMode();
};
