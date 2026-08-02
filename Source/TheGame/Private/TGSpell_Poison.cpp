#include "TGSpell_Poison.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "TGEffect.h"

UTGSpell_Poison::UTGSpell_Poison()
{
	// Настраиваем дефолтные параметры прямо в конструкторе
	TargetType = ESpellTargetType::Enemy; // Яд кидаем только во врагов[cite: 4, 5]
}

void UTGSpell_Poison::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid) return;

	ATGUnit* TargetUnit = Grid->HexGridData[TargetHexIndex].OccupyingUnit;
    
	if (TargetUnit)
	{
		// Проверяем, назначил ли ты класс эффекта в Блюпринте
		if (EffectToApply) 
		{
			// Передаем класс эффекта (а не текст и цифры)
			TargetUnit->ApplyEffect(EffectToApply); 
       
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, FString::Printf(TEXT("%s отравил %s!"), *Caster->GetName(), *TargetUnit->GetName()));
		}
		else
		{
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("ОШИБКА: Класс эффекта (EffectToApply) не выбран в Блюпринте заклинания!"));
		}
	}
}