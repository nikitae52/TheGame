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

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red, FString::Printf(TEXT("Мгновенный урон от Огня: %d!"), FireDamage));
}

void UTGEffect_Burning::OnTurnStart_Implementation(ATGUnit* Target)
{
	if (!Target) return;

	int32 FireDamage = FMath::RandRange(MinDamage, MaxDamage);
	// Обязательно указываем тип урона Fire!
	Target->ReceiveDamage(FireDamage, EDamageType::Fire, nullptr); 

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red, FString::Printf(TEXT("Периодический урон от Огня: %d!"), FireDamage));
}