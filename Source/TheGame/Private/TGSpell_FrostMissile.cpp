#include "TGSpell_FrostMissile.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "TGEffect.h"
#include "NiagaraFunctionLibrary.h" // <== НЕ ЗАБУДЬ ДОБАВИТЬ БИБЛИОТЕКУ!

UTGSpell_FrostMissile::UTGSpell_FrostMissile()
{
	TargetType = ESpellTargetType::AnyHex; // <== Теперь можно стрелять и по врагам, и просто в лужи!
	CastRange = 5;
	ManaCost = 3;
	APCost = 1;
}

void UTGSpell_FrostMissile::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid || TargetHexIndex < 0 || TargetHexIndex >= Grid->HexGridData.Num()) return;

	FHexTileData& TargetTile = Grid->HexGridData[TargetHexIndex];
	ATGUnit* MainTarget = TargetTile.OccupyingUnit;
	
	// === СПАВНИМ ТВОЙ VFX ВЗРЫВА ===
	if (ImpactVFX && Caster)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), ImpactVFX, TargetTile.WorldLocation, FRotator::ZeroRotator);
	}

	// Список тех, кто уже получил эффект от лужи (чтобы не дать двойной урон)
	TSet<ATGUnit*> ProcessedUnits; 

	// === 1. ПРОВЕРКА ВОДЫ В РАДИУСЕ 1 ГЕКСА ===
	int32 CenterQ = TargetTile.Q;
	int32 CenterR = TargetTile.R;

	// Массив координат для центра + 6 соседей (радиус 1)
	const FIntPoint Directions[7] = {
		FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(1, -1), FIntPoint(0, -1),
		FIntPoint(-1, 0), FIntPoint(-1, 1), FIntPoint(0, 1)
	};

	for (int32 i = 0; i < 7; i++)
	{
		int32 CheckIndex = Grid->GetTileIndexByCoords(CenterQ + Directions[i].X, CenterR + Directions[i].Y);
		if (CheckIndex != -1)
		{
			FHexTileData& Tile = Grid->HexGridData[CheckIndex];

			// Если нашли воду — замораживаем её в лед!
			if (Tile.SurfaceType == EHexSurfaceType::Water)
			{
				int32 RemainingDuration = Tile.SurfaceDuration;
				
				TArray<TSubclassOf<UTGEffect>> EmptyEffects;
				Grid->SetHexSurface(CheckIndex, EHexSurfaceType::Ice, RemainingDuration, EmptyEffects);
				
				if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "WaterFroze", "Вода замерзла і перетворилася на лід!").ToString());

				// Если в этой луже стоял юнит
				if (Tile.OccupyingUnit)
				{
					// Приковываем ко льду на 1 ход
					if (FrozenRootEffectClass) Tile.OccupyingUnit->ApplyEffect(FrozenRootEffectClass);
					
					// Накладываем усиленное обморожение на 3 хода
					if (FrostbiteEffectClass)
					{
						UTGEffect* FrostEffect = NewObject<UTGEffect>(Tile.OccupyingUnit, FrostbiteEffectClass);
						FrostEffect->CurrentDuration = 3; 
						Tile.OccupyingUnit->ActiveEffects.Add(FrostEffect);
						FrostEffect->OnApplied(Tile.OccupyingUnit);
					}
					ProcessedUnits.Add(Tile.OccupyingUnit);
				}
			}
		}
	}

	// === 2. ЛОГИКА ДЛЯ ОСНОВНОЙ ЦЕЛИ (Если она не замерзла во льду на шаге 1) ===
	if (MainTarget && !ProcessedUnits.Contains(MainTarget))
	{
		int32 FrostDuration = 1; // Базовая длительность, если он сухой

		// Проверяем, был ли юнит Мокрым (ищем эффект со словом Wet)
		bool bWasWet = false;
		for (int32 i = MainTarget->ActiveEffects.Num() - 1; i >= 0; i--)
		{
			if (MainTarget->ActiveEffects[i]->GetClass()->GetName().Contains("Wet"))
			{
				bWasWet = true;
				// Вода замерзла на нем, снимаем статус Мокрый
				MainTarget->ActiveEffects[i]->OnRemoved(MainTarget);
				MainTarget->ActiveEffects.RemoveAt(i);
				break;
			}
		}

		if (bWasWet)
		{
			FrostDuration = 2; // Был мокрый -> обморожение на 2 хода
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "WetTargetFrostbite", "Ціль була мокрою! Обмороження на 2 ходи.").ToString());
		}

		// Применяем финальное обморожение
		if (FrostbiteEffectClass)
		{
			UTGEffect* FrostEffect = NewObject<UTGEffect>(MainTarget, FrostbiteEffectClass);
			FrostEffect->CurrentDuration = FrostDuration;
			MainTarget->ActiveEffects.Add(FrostEffect);
			FrostEffect->OnApplied(MainTarget);
		}
	}
}