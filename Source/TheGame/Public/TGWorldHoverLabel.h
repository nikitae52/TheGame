#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGWorldHoverLabel.generated.h"

/** Small passive cursor label. Hit testing stays disabled so it cannot block world commands. */
UCLASS()
class THEGAME_API UTGWorldHoverLabel : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetSpeakerName(FText Name);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};
