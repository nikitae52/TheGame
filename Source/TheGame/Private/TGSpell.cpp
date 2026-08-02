#include "TGSpell.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"

TArray<int32> UTGSpell::GetValidTargets(ATGUnit* Caster, ATGHexGridManager* Grid)
{
	TArray<int32> ValidHexes;
	if (!Caster || !Grid) return ValidHexes;

	int32 CasterIndex = Caster->CurrentHexIndex;

	// Базовый алгоритм: перебираем всю сетку и проверяем дистанцию и тип цели
	for (int32 i = 0; i < Grid->HexGridData.Num(); i++)
	{
		int32 Dist = Grid->GetHexDistance(CasterIndex, i);
		if (Dist <= CastRange)
		{
			ATGUnit* TargetUnit = Grid->HexGridData[i].OccupyingUnit;

			switch (TargetType)
			{
			case ESpellTargetType::EmptyHex:
				if (!TargetUnit && Grid->HexGridData[i].bIsWalkable) ValidHexes.Add(i);
				break;
			case ESpellTargetType::Ally:
				if (TargetUnit && TargetUnit->TeamID == Caster->TeamID) ValidHexes.Add(i);
				break;
			case ESpellTargetType::Enemy:
				if (TargetUnit && TargetUnit->TeamID != Caster->TeamID) ValidHexes.Add(i);
				break;
			case ESpellTargetType::Any:
				if (TargetUnit) ValidHexes.Add(i);
				break;
			}
		}
	}

	return ValidHexes;
}

void UTGSpell::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	// Пустая реализация. Будет переопределяться в конкретных заклинаниях.
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Вызвано пустое базовое заклинание!"));
}