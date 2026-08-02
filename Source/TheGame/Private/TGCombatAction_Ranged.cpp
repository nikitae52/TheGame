// .cpp файл
#include "TGCombatAction_Ranged.h"
#include "TGUnit.h"
#include "TGProjectile.h"
#include "Engine/World.h"

void UTGCombatAction_Ranged::ExecuteAction(ATGUnit* Shooter, ATGUnit* Target, int32 Damage, EDamageType DamageType, bool bIsMiss)
{
	if (!Shooter || !Target || !Shooter->ProjectileClass) 
	{
		Shooter->CompleteAction();
		return;
	}

	FVector SpawnLocation = Shooter->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
		
	if (Shooter->RangedWeaponMesh && Shooter->RangedWeaponMesh->DoesSocketExist(TEXT("Projectile_Spawn_Socket")))
		SpawnLocation = Shooter->RangedWeaponMesh->GetSocketLocation(TEXT("Projectile_Spawn_Socket"));
	else if (Shooter->MainWeaponMesh && Shooter->MainWeaponMesh->DoesSocketExist(TEXT("Projectile_Spawn_Socket")))
		SpawnLocation = Shooter->MainWeaponMesh->GetSocketLocation(TEXT("Projectile_Spawn_Socket"));

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Shooter;
	SpawnParams.Instigator = Shooter->GetInstigator();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ATGProjectile* FiredProj = Shooter->GetWorld()->SpawnActor<ATGProjectile>(Shooter->ProjectileClass, SpawnLocation, Shooter->GetActorRotation(), SpawnParams);
	if (FiredProj) FiredProj->FireAtTarget(Shooter, Target, !bIsMiss, Damage, DamageType);
	else Shooter->CompleteAction();
}