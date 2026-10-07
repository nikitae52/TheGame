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
		// ВОДА: Испарение (Огонь не спавнится!)
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Normal, 0, nullptr);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::White, TEXT("ПШШШ... Огонь испарил воду!"));
		return; 
	}
	else if (TargetTile.SurfaceType == EHexSurfaceType::Oil)
	{
		// МАСЛО: Спавним КРАСНЫЙ огонь (эффект самого взрыва)
		if (NormalFireVFX && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), NormalFireVFX, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}
		
		// ТУТ ИЗМЕНЕНИЕ: Меняем 3 хода на 2 хода горения
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Fire, 2, BurningEffectToApply);
		
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Orange, TEXT("ВЗРЫВ! Масло вспыхнуло!"));
	}
	else if (TargetTile.SurfaceType == EHexSurfaceType::Poison)
	{
		// ЯД: Спавним ЗЕЛЕНЫЙ огонь
		if (GreenFireExplosionVFX && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), GreenFireExplosionVFX, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}

		// Логика разрастания тумана
		int32 Q = TargetTile.Q;
		int32 R = TargetTile.R;
		TSubclassOf<UTGEffect> PoisonEffect = TargetTile.SurfaceEffectClass;

		const FIntPoint Directions[7] = {
			FIntPoint(0, 0), 
			FIntPoint(1, 0), FIntPoint(1, -1), FIntPoint(0, -1),
			FIntPoint(-1, 0), FIntPoint(-1, 1), FIntPoint(0, 1)
		};

		for (int32 i = 0; i < 7; i++)
		{
			int32 NeighborIndex = Grid->GetTileIndexByCoords(Q + Directions[i].X, R + Directions[i].Y);
			if (NeighborIndex != -1 && Grid->HexGridData[NeighborIndex].bIsWalkable)
			{
				Grid->SetHexSurface(NeighborIndex, EHexSurfaceType::ToxicCloud, 2, PoisonEffect);
			}
		}
		
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Green, TEXT("ХИМРЕАКЦИЯ! Яд вспыхнул токсичным зеленым облаком!"));
		return; 
	}
	else
	{
		// ОБЫЧНАЯ ЗЕМЛЯ: Спавним КРАСНЫЙ огонь (просто визуальный эффект столба)
		if (NormalFireVFX && Caster)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Caster->GetWorld(), NormalFireVFX, TargetTile.WorldLocation, FRotator(90.0f, 0.0f, 0.0f));
		}

		// УБРАЛИ строчку Grid->SetHexSurface(...), чтобы пол не загорался!
	}

	// === 2. БОЕВАЯ ЛОГИКА: ПОДЖОГ ЮНИТА ===
	if (TargetUnit && BurningEffectToApply)
	{
		TargetUnit->ApplyEffect(BurningEffectToApply);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, FString::Printf(TEXT("%s поджег %s!"), *Caster->GetName(), *TargetUnit->GetName()));
	}
}