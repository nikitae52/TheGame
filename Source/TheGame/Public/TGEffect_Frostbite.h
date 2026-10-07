#pragma once
#include "CoreMinimal.h"
#include "TGEffect.h"
#include "TGEffect_Frostbite.generated.h"

UCLASS()
class THEGAME_API UTGEffect_Frostbite : public UTGEffect
{
	GENERATED_BODY()
public:
	UTGEffect_Frostbite();

	virtual void OnApplied_Implementation(class ATGUnit* Target) override;
	virtual void OnTurnStart_Implementation(class ATGUnit* Target) override;
};