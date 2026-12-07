#include "TGEffect_Poison.h"
#include "TGUnit.h"

UTGEffect_Poison::UTGEffect_Poison()
{
	MinDamage = 2;
	MaxDamage = 6;
}

// 1. Срабатывает МГНОВЕННО в момент броска заклинания
void UTGEffect_Poison::OnApplied_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 PoisonDamage = FMath::RandRange(MinDamage, MaxDamage);
	Target->ReceiveDamage(PoisonDamage, EDamageType::Poison, nullptr); // Наносим урон сразу

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Purple, FText::Format(NSLOCTEXT("CombatFeedback", "PoisonImpact", "Миттєва шкода від отрути: {0}!"), PoisonDamage).ToString());
}

// 2. Срабатывает КАЖДЫЙ РАЗ в начале хода врага
void UTGEffect_Poison::OnTurnStart_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 PoisonDamage = FMath::RandRange(MinDamage, MaxDamage);
	Target->ReceiveDamage(PoisonDamage, EDamageType::Poison, nullptr); // Наносим периодический урон[cite: 25]

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Purple, FText::Format(NSLOCTEXT("CombatFeedback", "PoisonTick", "Періодична шкода від отрути: {0}!"), PoisonDamage).ToString());
}