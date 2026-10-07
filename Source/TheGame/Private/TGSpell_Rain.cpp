#include "TGSpell_Rain.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"

UTGSpell_Rain::UTGSpell_Rain()
{
	TargetType = ESpellTargetType::Any; // Дождь можно кастовать куда угодно, в том числе на союзников
	CastRange = 5;
	ManaCost = 3;
	APCost = 1;
}

void UTGSpell_Rain::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid || TargetHexIndex < 0 || TargetHexIndex >= Grid->HexGridData.Num()) return;

	// 1. Очищаем гекс и разливаем Воду на 3 хода
	Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Water, 3, WetEffectClass);

	// 2. Наносим эффект "Мокрый" СРАЗУ, если на гексе кто-то стоит в момент каста
	ATGUnit* TargetUnit = Grid->HexGridData[TargetHexIndex].OccupyingUnit;
	if (TargetUnit && WetEffectClass)
	{
		TargetUnit->ApplyEffect(WetEffectClass);
	}

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan, TEXT("Злива! Поверхня залита водою."));
}