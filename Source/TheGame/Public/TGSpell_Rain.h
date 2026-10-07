#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_Rain.generated.h"

UCLASS()
class THEGAME_API UTGSpell_Rain : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_Rain();

	// Класс эффекта, который мы будем применять (Выберем BP_Effect_Wet в редакторе)
	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	TSubclassOf<class UTGEffect> WetEffectClass;

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};