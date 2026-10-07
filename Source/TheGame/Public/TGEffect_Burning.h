#pragma once

#include "CoreMinimal.h"
#include "TGEffect.h"
#include "TGEffect_Burning.generated.h"

UCLASS(Blueprintable)
class THEGAME_API UTGEffect_Burning : public UTGEffect
{
	GENERATED_BODY()
	
public:
	UTGEffect_Burning();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire Stats")
	int32 MinDamage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire Stats")
	int32 MaxDamage;

	virtual void OnApplied_Implementation(class ATGUnit* Target) override;
	virtual void OnTurnStart_Implementation(class ATGUnit* Target) override;
};