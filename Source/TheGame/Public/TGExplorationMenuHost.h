#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGExplorationMenuHost.generated.h"

/** Modal backdrop and Escape handling around the existing designer widgets. */
UCLASS()
class THEGAME_API UTGExplorationMenuHost : public UUserWidget
{
    GENERATED_BODY()
public:
    UTGExplorationMenuHost(const FObjectInitializer& Initializer);
    void SetMenuContent(UUserWidget* Content,const FName CloseButtonName);
    FSimpleMulticastDelegate OnCloseRequested;
    UFUNCTION(BlueprintCallable) void RequestClose();
protected:
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
};
