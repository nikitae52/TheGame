#include "TGEffect_Wet.h"
#include "TGUnit.h"

UTGEffect_Wet::UTGEffect_Wet()
{
	BaseDurationRounds = 2; // Эффект влаги держится 2 хода
}

void UTGEffect_Wet::OnApplied_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	// В будущем здесь можно отнимать сопротивление к молнии:
	// Target->DamageResistances[EDamageType::Lightning] -= 0.5f;

	// Ищем и удаляем эффект горения, если он есть (Вода тушит Огонь)
	for (int32 i = Target->ActiveEffects.Num() - 1; i >= 0; i--)
	{
		if (Target->ActiveEffects[i]->GetClass()->GetName().Contains("Burning"))
		{
			Target->ActiveEffects[i]->OnRemoved(Target);
			Target->ActiveEffects.RemoveAt(i);
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "WaterExtinguishedFire", "Вода загасила вогонь на бійцеві!").ToString());
			break;
		}
	}

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Blue, FText::Format(NSLOCTEXT("CombatFeedback", "UnitWet", "{0} тепер МОКРИЙ!"), FText::AsCultureInvariant(Target->GetName())).ToString());
}

void UTGEffect_Wet::OnRemoved_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	// В будущем здесь нужно возвращать сопротивление к молнии обратно
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::White, FText::Format(NSLOCTEXT("CombatFeedback", "UnitDry", "{0} висох."), FText::AsCultureInvariant(Target->GetName())).ToString());
}