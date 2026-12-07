#include "TGSpell_Oil.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"

UTGSpell_Oil::UTGSpell_Oil()
{
	TargetType = ESpellTargetType::AnyNonAlly; 
	CastRange = 5;
	ManaCost = 4;
	APCost = 1;
}

void UTGSpell_Oil::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid) return;

	EHexSurfaceType CurrentSurface = Grid->HexGridData[TargetHexIndex].SurfaceType;

	if (CurrentSurface == EHexSurfaceType::Poison)
	{
		// Забираем ВЕСЬ массив эффектов из старой лужи яда!
		TArray<TSubclassOf<UTGEffect>> ExistingPoisonEffects = Grid->HexGridData[TargetHexIndex].SurfaceEffectClasses;
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::PoisonOil, 3, ExistingPoisonEffects);
	}
	else if (CurrentSurface != EHexSurfaceType::PoisonOil)
	{
		// Передаем пустой массив для обычного масла (эффектов нет)
		TArray<TSubclassOf<UTGEffect>> EmptyEffects;
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Oil, 3, EmptyEffects);
	}

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Yellow, NSLOCTEXT("CombatFeedback", "OilSpilled", "Розлито мастило!").ToString());
}