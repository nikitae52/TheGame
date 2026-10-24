#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "TGEffect.generated.h"

class ATGUnit; // Forward declaration

UCLASS(Blueprintable, BlueprintType, Abstract)
class THEGAME_API UTGEffect : public UObject
{
	GENERATED_BODY()

public:
	// Явный конструктор (спасает от ошибок UHT)
	UTGEffect();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
	FName EffectName;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
	UTexture2D* EffectIcon; // Иконка для интерфейса

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
	FText EffectDescription;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
	int32 BaseDurationRounds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Effect")
	int32 CurrentDuration;

	UFUNCTION(BlueprintNativeEvent, Category = "Effect Logic")
	void OnApplied(ATGUnit* Target);
	virtual void OnApplied_Implementation(ATGUnit* Target);

	UFUNCTION(BlueprintNativeEvent, Category = "Effect Logic")
	void OnTurnStart(ATGUnit* Target);
	virtual void OnTurnStart_Implementation(ATGUnit* Target);

	UFUNCTION(BlueprintNativeEvent, Category = "Effect Logic")
	void OnRemoved(ATGUnit* Target);
	virtual void OnRemoved_Implementation(ATGUnit* Target);
};