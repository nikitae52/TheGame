// .h файл
#pragma once
#include "CoreMinimal.h"
#include "TGCombatAction_Base.h"
#include "TGCombatAction_Ranged.generated.h"

UCLASS(Blueprintable, meta=(BlueprintSpawnableComponent))
class THEGAME_API UTGCombatAction_Ranged : public UTGCombatAction_Base
{
	GENERATED_BODY()
public:
	virtual void ExecuteAction(class ATGUnit* Shooter, class ATGUnit* Target, int32 Damage, EDamageType DamageType, bool bIsMiss) override;
};