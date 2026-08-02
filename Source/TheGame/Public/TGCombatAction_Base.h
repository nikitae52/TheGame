#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGUnit.h" // Обязательно, чтобы класс знал про EDamageType
#include "TGCombatAction_Base.generated.h"

UCLASS(Abstract, Blueprintable, ClassGroup=(Combat))
class THEGAME_API UTGCombatAction_Base : public UActorComponent
{
	GENERATED_BODY()
public:	
	UTGCombatAction_Base();

	// Проверь, чтобы название и параметры совпадали буква в букву:
	virtual void ExecuteAction(class ATGUnit* Shooter, class ATGUnit* Target, int32 Damage, EDamageType DamageType, bool bIsMiss) { }
};