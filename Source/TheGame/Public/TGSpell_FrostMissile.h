#pragma once
#include "CoreMinimal.h"
#include "TGSpell.h"
#include "TGSpell_FrostMissile.generated.h"

class UNiagaraSystem; // <== Указываем, что будем использовать Ниагару

UCLASS()
class THEGAME_API UTGSpell_FrostMissile : public UTGSpell
{
	GENERATED_BODY()
public:
	UTGSpell_FrostMissile();

	UPROPERTY(EditDefaultsOnly, Category = "Spell Settings")
	TSubclassOf<class UTGEffect> FrostbiteEffectClass;

	UPROPERTY(EditDefaultsOnly, Category = "Spell Settings")
	TSubclassOf<class UTGEffect> FrozenRootEffectClass;

	// === ДОБАВЛЯЕМ СЛОТ ДЛЯ ТВОЕГО VFX ===
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	UNiagaraSystem* ImpactVFX;

	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid) override;
};