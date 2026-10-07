#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_Oil.generated.h"

UCLASS()
class THEGAME_API UTGSpell_Oil : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_Oil();

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};