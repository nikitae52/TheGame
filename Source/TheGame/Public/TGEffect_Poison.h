#pragma once

#include "CoreMinimal.h"
#include "TGEffect.h"
#include "TGEffect_Poison.generated.h"

class ATGUnit;

UCLASS(Blueprintable)
class THEGAME_API UTGEffect_Poison : public UTGEffect
{
	GENERATED_BODY()

public:
	UTGEffect_Poison();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poison Stats")
	int32 MinDamage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poison Stats")
	int32 MaxDamage;

	// Добавляем функцию мгновенного срабатывания!
	virtual void OnApplied_Implementation(ATGUnit* Target) override;

	virtual void OnTurnStart_Implementation(ATGUnit* Target) override;
};