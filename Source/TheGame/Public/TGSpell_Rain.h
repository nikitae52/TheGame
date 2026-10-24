#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_Rain.generated.h"

class UTGEffect;

UCLASS()
class THEGAME_API UTGSpell_Rain : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_Rain();

	UPROPERTY(EditDefaultsOnly, Category = "Spell")
	TSubclassOf<class UTGEffect> WetEffectClass;

	// Блюпринт тучи с логикой затухания
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TSubclassOf<class AActor> RainCloudActorClass;

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};