#pragma once
#include "CoreMinimal.h"
#include "TGEffect.h"
#include "TGEffect_FrozenRoot.generated.h"

UCLASS()
class THEGAME_API UTGEffect_FrozenRoot : public UTGEffect
{
	GENERATED_BODY()
public:
	UTGEffect_FrozenRoot();

	virtual void OnApplied_Implementation(class ATGUnit* Target) override;
	virtual void OnRemoved_Implementation(class ATGUnit* Target) override;
};