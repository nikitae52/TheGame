#include "TGCombatAction_Ranged.h"
#include "TGUnit.h"
#include "TGProjectile.h"
#include "Engine/World.h"

void UTGCombatAction_Ranged::ExecuteAction(ATGUnit* Shooter, ATGUnit* Target, int32 Damage, EDamageType DamageType, bool bIsMiss)
{
	// Базовые проверки
	if (!Shooter || !Target || !Shooter->ProjectileClass) 
	{
		if (Shooter) Shooter->CompleteAction();
		return;
	}

	// 1. Получаем список всех точек, откуда должны вылететь стрелы (от всех живых солдат)
	TArray<FVector> MuzzleLocations = Shooter->GetSquadMuzzleLocations(TEXT("Projectile_Spawn_Socket"));

	// Если по какой-то причине точек нет (хотя такого быть не должно), делаем фолбэк:
	if (MuzzleLocations.Num() == 0)
	{
		MuzzleLocations.Add(Shooter->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f));
	}

	// 2. Общие параметры спавна для всех стрел
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Shooter;
	SpawnParams.Instigator = Shooter->GetInstigator();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 3. Запускаем цикл спавна стрел по одной из каждой точки (для каждого живого лучника)
	for (int32 i = 0; i < MuzzleLocations.Num(); ++i)
	{
		FVector StartLoc = MuzzleLocations[i];
		FVector DirectionToTarget = Target->GetActorLocation() - StartLoc;
		FRotator LookRot = DirectionToTarget.Rotation();

		// Спавним саму стрелу
		ATGProjectile* FiredProj = Shooter->GetWorld()->SpawnActor<ATGProjectile>(Shooter->ProjectileClass, StartLoc, LookRot, SpawnParams);
		
		if (FiredProj) 
		{
			// === ГЛАВНАЯ МАГИЯ ТАКТИЧЕСКИХ ИГР ===
			if (i == 0) 
			{
				// ПЕРВАЯ СТРЕЛА (от командира): Настоящая Боевая! 
				// Она несет в себе весь урон отряда и передаст ход (CompleteAction) при попадании.
				FiredProj->Tags.Add(TEXT("MainArrow"));   // <-- ДОБАВИТЬ
				FiredProj->FireAtTarget(Shooter, Target, !bIsMiss, Damage, DamageType);
			}
			else 
			{
				// ОСТАЛЬНЫЕ СТРЕЛЫ: Визуальные (Декоративные)!
				// Наносят 0 урона, чтобы враг не получил урон несколько раз подряд.
				FiredProj->FireAtTarget(Shooter, Target, !bIsMiss, 0, DamageType); 
				
				// Немного смещаем их цель в случайную сторону (разброс залпа), 
				// чтобы они летели "кучей", а не втыкались строго в одну пиксельную точку
				if (FiredProj->TargetUnit)
				{
					// Если в твоем TGProjectile.cpp цель хранится как вектор TargetLocation:
					// FiredProj->TargetLocation += FVector(FMath::RandRange(-40.0f, 40.0f), FMath::RandRange(-40.0f, 40.0f), FMath::RandRange(-20.0f, 20.0f));
				}
			}
		}
	}

	// Важно: Мы НЕ вызываем здесь Shooter->CompleteAction();
	// Потому что ход должен передаться только тогда, когда первая (главная) стрела долетит и ударит врага.
	// Твой класс ATGProjectile должен сам вызвать Shooter->CompleteAction() внутри своего метода OnHit / OnTargetReached.
}