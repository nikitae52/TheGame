#include "TGSpell_FirePillar.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "TGEffect.h"
#include "NiagaraFunctionLibrary.h" 

UTGSpell_FirePillar::UTGSpell_FirePillar()
{
	TargetType = ESpellTargetType::AnyNonAlly; 
	CastRange = 5;
}

void UTGSpell_FirePillar::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid || TargetHexIndex < 0 || TargetHexIndex >= Grid->HexGridData.Num()) return;

	FHexTileData& TargetTile = Grid->HexGridData[TargetHexIndex];
	ATGUnit* TargetUnit = TargetTile.OccupyingUnit;

	// === 1. СИСТЕМНЫЙ ГЕЙМПЛЕЙ: ВЗАИМОДЕЙСТВИЕ СО СТИХИЯМИ ===
	
	if (TargetTile.SurfaceType == EHexSurfaceType::Water)
	{
		// ВОДА: Испарение (передаем пустой массив эффектов)
		TArray<TSubclassOf<UTGEffect>> EmptyEffects;
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Normal, 0, EmptyEffects);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::White, NSLOCTEXT("CombatFeedback", "WaterEvaporated", "ПШШШ… Вогонь випарував воду!").ToString());
		return; 
	}
	else if (TargetTile.SurfaceType == EHexSurfaceType::Oil)
	{
		// МАСЛО: Спавним КРАСНЫЙ огонь
		if (NormalFireVFX && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), NormalFireVFX, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}
		
		TArray<TSubclassOf<UTGEffect>> FireEffects;
		if (BurningEffectToApply) FireEffects.Add(BurningEffectToApply);

		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Fire, 2, FireEffects);
		
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Orange, NSLOCTEXT("CombatFeedback", "OilIgnited", "ВИБУХ! Олія спалахнула!").ToString());
	}
	else if (TargetTile.SurfaceType == EHexSurfaceType::Poison)
	{
		// ЯД: Спавним ЗЕЛЕНЫЙ огонь
		if (GreenFireExplosionVFX && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), GreenFireExplosionVFX, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}

		// Берем массив яда из лужи
		TArray<TSubclassOf<UTGEffect>> PoisonEffects = TargetTile.SurfaceEffectClasses;

		int32 Q = TargetTile.Q;
		int32 R = TargetTile.R;

		const FIntPoint Directions[7] = {
			FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(1, -1), FIntPoint(0, -1),
			FIntPoint(-1, 0), FIntPoint(-1, 1), FIntPoint(0, 1)
		};

		for (int32 i = 0; i < 7; i++)
		{
			int32 NeighborIndex = Grid->GetTileIndexByCoords(Q + Directions[i].X, R + Directions[i].Y);
			if (NeighborIndex != -1 && Grid->HexGridData[NeighborIndex].bIsWalkable)
			{
				Grid->SetHexSurface(NeighborIndex, EHexSurfaceType::ToxicCloud, 2, PoisonEffects);
			}
		}
		
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Green, NSLOCTEXT("CombatFeedback", "PoisonIgnited", "ХІМІЧНА РЕАКЦІЯ! Отрута спалахнула зеленою хмарою!").ToString());
		return; 
	}
	else if (TargetTile.SurfaceType == EHexSurfaceType::PoisonOil)
	{
		// 1. Моментальный визуальный эффект ВЗРЫВА заклинания
		UNiagaraSystem* FirePillarToSpawn = PoisonOilExplosionVFX ? PoisonOilExplosionVFX : NormalFireVFX;
		if (FirePillarToSpawn && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), FirePillarToSpawn, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}

		// === 2. СОЗДАЕМ МАССИВ ДВОЙНОГО УРОНА ДЛЯ ЦЕНТРА ===
		TArray<TSubclassOf<UTGEffect>> PoisonOilFireEffects;
		if (BurningEffectToApply) PoisonOilFireEffects.Add(BurningEffectToApply); 
		if (ToxicSmokeEffectToApply) PoisonOilFireEffects.Add(ToxicSmokeEffectToApply); 

		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::PoisonOil_Fire, 2, PoisonOilFireEffects);

		// === 3. СОЗДАЕМ МАССИВ ТОЛЬКО ДЛЯ ДЫМА ===
		TArray<TSubclassOf<UTGEffect>> SmokeEffects;
		if (ToxicSmokeEffectToApply) SmokeEffects.Add(ToxicSmokeEffectToApply);

		int32 Q = TargetTile.Q;
		int32 R = TargetTile.R;

		const FIntPoint Directions[6] = {
			FIntPoint(1, 0), FIntPoint(1, -1), FIntPoint(0, -1),
			FIntPoint(-1, 0), FIntPoint(-1, 1), FIntPoint(0, 1)
		};

		for (int32 i = 0; i < 6; i++)
		{
			int32 NeighborIndex = Grid->GetTileIndexByCoords(Q + Directions[i].X, R + Directions[i].Y);
			if (NeighborIndex != -1 && Grid->HexGridData[NeighborIndex].bIsWalkable)
			{
				Grid->SetHexSurface(NeighborIndex, EHexSurfaceType::PoisonOil_ToxicCloud, 2, SmokeEffects);
			}
		}
	}
	else
	{
		// ОБЫЧНАЯ ЗЕМЛЯ: Спавним КРАСНЫЙ огонь (просто визуальный эффект столба)
		if (NormalFireVFX && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), NormalFireVFX, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}
	}

	// === 2. БОЕВАЯ ЛОГИКА: ПОДЖОГ ЮНИТА ===
	if (TargetUnit && BurningEffectToApply)
	{
		TargetUnit->ApplyEffect(BurningEffectToApply);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, FText::Format(NSLOCTEXT("CombatFeedback", "UnitIgnited", "{0} підпалює {1}!"), FText::AsCultureInvariant(Caster->GetName()), FText::AsCultureInvariant(TargetUnit->GetName())).ToString());
	}
}