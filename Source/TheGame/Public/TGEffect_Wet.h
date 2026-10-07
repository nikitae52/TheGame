#pragma once

#include "CoreMinimal.h"
#include "TGEffect.h"
#include "TGEffect_Wet.generated.h"

UCLASS()
class THEGAME_API UTGEffect_Wet : public UTGEffect
{
	GENERATED_BODY()
	
public:
	UTGEffect_Wet();

	virtual void OnApplied_Implementation(class ATGUnit* Target) override;
	virtual void OnRemoved_Implementation(class ATGUnit* Target) override;
};