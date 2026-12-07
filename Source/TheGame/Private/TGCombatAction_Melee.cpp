// .cpp файл
#include "TGCombatAction_Melee.h"
#include "TGUnit.h"

void UTGCombatAction_Melee::ExecuteAction(ATGUnit* Shooter, ATGUnit* Target, int32 Damage, EDamageType DamageType, bool bIsMiss)
{
	if (!Shooter || !Target) return;
	if (!bIsMiss) Target->ReceiveDamage(Damage, DamageType, Shooter);
	Shooter->CompleteMeleeAttack(Target);
}
