#pragma once

#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_FirePillar.generated.h"

class UTGEffect;
class UNiagaraSystem; 

UCLASS()
class THEGAME_API UTGSpell_FirePillar : public UTGSpell
{
	GENERATED_BODY()
	
public:
	UTGSpell_FirePillar();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	TSubclassOf<UTGEffect> BurningEffectToApply;

	// Эффект яда для дыма (на 1 ход)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	TSubclassOf<UTGEffect> ToxicSmokeEffectToApply;

	// === СТАНДАРТНЫЙ ВЗРЫВ (Красный) ===
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	UNiagaraSystem* NormalFireVFX;

	// === ВЗРЫВ ОТ ЯДА (Зеленый) ===
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	UNiagaraSystem* GreenFireExplosionVFX;
	
	// === ВЗРЫВ ОТ ЯДОВИТОГО МАСЛА (Моментальный столб) ===
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	UNiagaraSystem* PoisonOilExplosionVFX;

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};