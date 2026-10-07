#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "TGSpell.generated.h"

// Кому можно кастовать этот скилл?
UENUM(BlueprintType)
enum class ESpellTargetType : uint8
{
	Ally      UMETA(DisplayName = "Союзник"),
	Enemy     UMETA(DisplayName = "Враг"),
	Any       UMETA(DisplayName = "Любой юнит"),
	EmptyHex  UMETA(DisplayName = "Пустой гекс (АоЕ/Телепорт)"),
	AnyNonAlly  UMETA(DisplayName = "Любой гекс кроме союзников"),
	AnyHex UMETA(DisplayName = "Любой гекс"),
};

UCLASS(Abstract, Blueprintable, EditInlineNew)
class THEGAME_API UTGSpell : public UObject
{
	GENERATED_BODY()

public:
	
		
	// --- Настройки заклинания (будут видны в Блюпринте) ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI Settings")
	FText SpellTitle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI Settings")
	FText SpellDescription;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI Settings")
	class UTexture2D* SpellIcon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	int32 ManaCost = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	int32 APCost = 1; // Сколько Очков Действия стоит каст

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	int32 CastRange = 15; // Дальность применения

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spell Settings")
	ESpellTargetType TargetType = ESpellTargetType::Enemy;

	// --- Виртуальные функции для переопределения ---
	
	// 1. Поиск доступных целей (чтобы контроллер знал, где рисовать фиолетовую сетку)
	virtual TArray<int32> GetValidTargets(class ATGUnit* Caster, class ATGHexGridManager* Grid);

	// 2. Само выполнение заклинания
	virtual void ExecuteSpell(class ATGUnit* Caster, int32 TargetHexIndex, class ATGHexGridManager* Grid);
};