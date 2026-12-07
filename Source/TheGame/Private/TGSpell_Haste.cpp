#include "TGSpell_Haste.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "TGEffect.h"

UTGSpell_Haste::UTGSpell_Haste()
{
	// Настраиваем дефолтные параметры прямо в конструкторе
	TargetType = ESpellTargetType::Ally; // Ускорять можно только своих!
}

void UTGSpell_Haste::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid) return;

	ATGUnit* TargetUnit = Grid->HexGridData[TargetHexIndex].OccupyingUnit;
    
	if (TargetUnit)
	{
		// Проверяем, не забыл ли ты указать класс эффекта в редакторе UE
		if (EffectToApply) 
		{
			// ПЕРЕДАЕМ КЛАСС ЭФФЕКТА! Юнит сам создаст объект и запустит его логику.
			TargetUnit->ApplyEffect(EffectToApply);
	       
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "HasteApplied", "На бійця накладено прискорення!").ToString());
		}
		else
		{
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "SpellEffectFailed", "Не вдалося застосувати ефект заклинання.").ToString());
		}
	}
}