#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_FirePillar.generated.h"

class UTGEffect;
class UNiagaraSystem; // Заблаговременно объявляем класс Ниагары

UCLASS()
class THEGAME_API UTGSpell_FirePillar : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_FirePillar();

	// Эффект горения, который будет накладываться на гекс и на цель
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	TSubclassOf<UTGEffect> BurningEffectToApply;

	// === СТАНДАРТНЫЙ ОГОНЬ (Красный) ===
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	UNiagaraSystem* NormalFireVFX;

	// === ЗЕЛЕНЫЙ ОГОНЬ (Только для реакции с Ядом) ===
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	UNiagaraSystem* GreenFireExplosionVFX;

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};