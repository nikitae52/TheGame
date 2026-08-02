#include "TGEffect_Haste.h"
#include "TGUnit.h" // Чтобы знать, кому давать ОД

UTGEffect_Haste::UTGEffect_Haste()
{
	BonusMovementPoints = 2; // Значение по умолчанию
}

void UTGEffect_Haste::OnApplied_Implementation(ATGUnit* Target)
{
	if (Target)
	{
		Target->CurrentMovementPoints += BonusMovementPoints;
	}
}

void UTGEffect_Haste::OnTurnStart_Implementation(ATGUnit* Target)
{
	if (Target)
	{
		Target->CurrentMovementPoints += BonusMovementPoints;
	}
}