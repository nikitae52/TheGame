#include "TGSpell_Poison.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "TGEffect.h"

UTGSpell_Poison::UTGSpell_Poison()
{
	// Настраиваем дефолтные параметры прямо в конструкторе
	TargetType = ESpellTargetType::AnyNonAlly; // <== МЕНЯЕМ ТУТ
}

void UTGSpell_Poison::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid) return;

	// 1. Разливаем лужу
	Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Poison, 3, EffectToApply);

	// === ИСПРАВЛЕНИЕ БАГОВ 1 И 2 ===
	// 2. Наносим отравление СРАЗУ, если на гексе кто-то стоит
	ATGUnit* TargetUnit = Grid->HexGridData[TargetHexIndex].OccupyingUnit;
	if (TargetUnit && EffectToApply)
	{
		TargetUnit->ApplyEffect(EffectToApply);
	}
}