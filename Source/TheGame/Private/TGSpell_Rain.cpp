#include "TGSpell_Rain.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"

UTGSpell_Rain::UTGSpell_Rain()
{
	TargetType = ESpellTargetType::AnyHex; 
	CastRange = 5;
	ManaCost = 3;
	APCost = 1;
}

void UTGSpell_Rain::ExecuteSpell(ATGUnit* Caster, int32 TargetHexIndex, ATGHexGridManager* Grid)
{
	if (!Grid || TargetHexIndex < 0 || TargetHexIndex >= Grid->HexGridData.Num()) return;

	FHexTileData& Tile = Grid->HexGridData[TargetHexIndex];

	// Формируем массив эффектов (Мокрый)
	TArray<TSubclassOf<UTGEffect>> WetEffects;
	if (WetEffectClass) WetEffects.Add(WetEffectClass);

	// 1. СПАВН НЕЗАВИСИМОЙ ТУЧИ СТРОГО НАД ОДНИМ ГЕКСОМ
	if (Tile.bIsWalkable && RainCloudActorClass && Caster)
	{
		FVector CloudLocation = Tile.WorldLocation + FVector(0.0f, 0.0f, 300.0f); // Высота
		
		AActor* CloudActor = Caster->GetWorld()->SpawnActor<AActor>(RainCloudActorClass, CloudLocation, FRotator::ZeroRotator);

		Tile.ActiveCloudActor = CloudActor;
		Tile.CloudDuration = 2; // Туча живет 2 хода
	}

	// 2. ЛОГИКА ЛУЖИ НА ЗЕМЛЕ (СТРОГО ПОД ЭТОЙ ЖЕ ТУЧЕЙ)
	if (Tile.SurfaceType == EHexSurfaceType::Fire || Tile.SurfaceType == EHexSurfaceType::PoisonOil_Fire)
	{
		TArray<TSubclassOf<UTGEffect>> EmptyEffects;
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Normal, 0, EmptyEffects);
	}
	else if (Tile.SurfaceType != EHexSurfaceType::Oil && Tile.SurfaceType != EHexSurfaceType::Poison && Tile.SurfaceType != EHexSurfaceType::PoisonOil)
	{
		Grid->SetHexSurface(TargetHexIndex, EHexSurfaceType::Water, 4, WetEffects); // Вода живет 1 ход
		if (Tile.OccupyingUnit && WetEffectClass)
		{
			Tile.OccupyingUnit->ApplyEffect(WetEffectClass);
		}
	}

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "RainCast", "Злива! Хмара з'явилася над обраним гексом.").ToString());
}