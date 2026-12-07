#include "TGEffect_Frostbite.h"
#include "TGUnit.h"

UTGEffect_Frostbite::UTGEffect_Frostbite()
{
	BaseDurationRounds = 1; // Базовая длительность (может меняться заклинанием)
}

void UTGEffect_Frostbite::OnApplied_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 FrostDamage = FMath::RandRange(2, 3);
	Target->ReceiveDamage(FrostDamage, EDamageType::Frost, nullptr); // У тебя уже есть тип урона Frost!

	// Замедление СРАЗУ при попадании
	if (Target->CurrentMovementPoints > 0) Target->CurrentMovementPoints -= 1;

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan, FText::Format(NSLOCTEXT("CombatFeedback", "FrostbiteImpact", "Обмороження! Шкода: {0}, -1 ОД"), FrostDamage).ToString());
}

void UTGEffect_Frostbite::OnTurnStart_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 FrostDamage = FMath::RandRange(2, 3);
	Target->ReceiveDamage(FrostDamage, EDamageType::Frost, nullptr);

	// Замедление в начале каждого хода, пока висит дебафф
	if (Target->CurrentMovementPoints > 0) Target->CurrentMovementPoints -= 1;

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan, FText::Format(NSLOCTEXT("CombatFeedback", "FrostbiteTick", "Холод пронизує! Шкода: {0}, -1 ОД"), FrostDamage).ToString());
}