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
				// === ДОБАВЛЕНО: Новый тип для системных луж и АоЕ заклинаний ===
			case ESpellTargetType::AnyNonAlly:
				// Разрешаем пустые проходимые гексы ИЛИ гексы, где стоят враги
				if ((!TargetUnit && Grid->HexGridData[i].bIsWalkable) || (TargetUnit && TargetUnit->TeamID != Caster->TeamID))
				{
					ValidHexes.Add(i);
				}
				break;
				case ESpellTargetType::AnyHex:
					// Разрешаем, если гекс проходим (пустая земля) ИЛИ если там кто-то стоит (враг/союзник)
					if (Grid->HexGridData[i].bIsWalkable || TargetUnit)
					{
						ValidHexes.Add(i);
					}
				break;
			}
			
		}
	}

	return ValidHexes;
}

void UTGSpell::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	// Пустая реализация. Будет переопределяться в конкретных заклинаниях.
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "SpellUnconfigured", "Це заклинання ще не налаштовано.").ToString());
}