#include "TGSpell_Oil.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"

UTGSpell_Oil::UTGSpell_Oil()
{
	// Масло можно разливать на пустую землю или под ноги врагам
	TargetType = ESpellTargetType::AnyNonAlly; 
	CastRange = 5;
	ManaCost = 4;
	APCost = 1;
}

void UTGSpell_Oil::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid) return;

	// Разливаем масло на 3 хода. Эффект на юнита сразу не вешаем (масло само по себе не дамажит, пока не загорится)
	Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Oil, 3, nullptr);

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Yellow, TEXT("Розлито мастило!"));
}