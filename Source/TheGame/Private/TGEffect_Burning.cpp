#include "TGEffect_Burning.h"
#include "TGUnit.h"

UTGEffect_Burning::UTGEffect_Burning()
{
	MinDamage = 3;
	MaxDamage = 8;
}

void UTGEffect_Burning::OnApplied_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 FireDamage = FMath::RandRange(MinDamage, MaxDamage);
	// Обязательно указываем тип урона Fire!
	Target->ReceiveDamage(FireDamage, EDamageType::Fire, nullptr); 

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red, FText::Format(NSLOCTEXT("CombatFeedback", "FireImpact", "Миттєва шкода від вогню: {0}!"), FireDamage).ToString());
}

void UTGEffect_Burning::OnTurnStart_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 FireDamage = FMath::RandRange(MinDamage, MaxDamage);
	// Обязательно указываем тип урона Fire!
	Target->ReceiveDamage(FireDamage, EDamageType::Fire, nullptr); 

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red, FText::Format(NSLOCTEXT("CombatFeedback", "FireTick", "Періодична шкода від вогню: {0}!"), FireDamage).ToString());
}