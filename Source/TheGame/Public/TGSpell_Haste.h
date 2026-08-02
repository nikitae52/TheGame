#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_Haste.generated.h"
class UTGEffect;
UCLASS()
class THEGAME_API UTGSpell_Haste : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_Haste();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	TSubclassOf<UTGEffect> EffectToApply;
	
	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};