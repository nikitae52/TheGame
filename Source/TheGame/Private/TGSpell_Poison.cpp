#include "TGSpell_Poison.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "TGEffect.h"

UTGSpell_Poison::UTGSpell_Poison()
{
	TargetType = ESpellTargetType::AnyNonAlly; 
}

void UTGSpell_Poison::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid) return;

	EHexSurfaceType CurrentSurface = Grid->HexGridData[TargetHexIndex].SurfaceType;

	// === Создаем массив для передачи эффекта ===
	TArray<TSubclassOf<UTGEffect>> PoisonEffects;
	if (EffectToApply) PoisonEffects.Add(EffectToApply);

	// 1. Проверяем комбинации
	if (CurrentSurface == EHexSurfaceType::Oil)
	{
		// Масло + Яд = Ядовитое масло
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::PoisonOil, 3, PoisonEffects);
	}
	else if (CurrentSurface != EHexSurfaceType::PoisonOil)
	{
		// Пустой гекс или Вода -> становятся Ядом
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Poison, 3, PoisonEffects);
	}

	// 2. Наносим отравление СРАЗУ, если на гексе кто-то стоит
	ATGUnit* TargetUnit = Grid->HexGridData[TargetHexIndex].OccupyingUnit;
	if (TargetUnit && EffectToApply)
	{
		TargetUnit->ApplyEffect(EffectToApply);
	}
}