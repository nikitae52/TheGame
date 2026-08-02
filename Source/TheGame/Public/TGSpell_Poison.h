// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_Poison.generated.h"

class UTGEffect;

UCLASS()
class THEGAME_API UTGSpell_Poison : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_Poison();
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	TSubclassOf<UTGEffect> EffectToApply;
	
	

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};
