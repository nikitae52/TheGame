#pragma once

#include "CoreMinimal.h"
#include "TGEffect.h"
#include "TGEffect_Haste.generated.h"

class ATGUnit;

UCLASS(Blueprintable)
class THEGAME_API UTGEffect_Haste : public UTGEffect
{
	GENERATED_BODY()

public:
	UTGEffect_Haste();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Haste Stats")
	int32 BonusMovementPoints;
	
	virtual void OnApplied_Implementation(ATGUnit* Target) override;
	
	virtual void OnTurnStart_Implementation(ATGUnit* Target) override;
};