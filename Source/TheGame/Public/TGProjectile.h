#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "TGUnit.h"
#include "TGProjectile.generated.h"
UCLASS()
class THEGAME_API ATGProjectile : public AActor
{
	GENERATED_BODY()
	
public:	
	ATGProjectile();

protected:
	virtual void BeginPlay() override;

	// Функция, которая срабатывает при физическом столкновении
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	
	// Срабатывает, когда умирает и исчезает тот, в кого мы воткнулись
	UFUNCTION()
	void OnTargetDestroyed(AActor* DestroyedActor);

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float FlightSpeed = 1500.0f;
	// Универсальный меш снаряда (Сюда можно вставить стрелу, фаербол, камень)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UStaticMeshComponent* ProjectileMesh;

	// Компонент, который берет на себя всю физику полета и гравитацию
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UProjectileMovementComponent* ProjectileMovement;

	// Главная функция запуска
	void FireAtTarget(class ATGUnit* Shooter, class ATGUnit* Target, bool bIsHit, int32 Damage, enum EDamageType DamageType);
	
	// Крошечная сфера-наконечник, которая будет регистрировать попадания
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class USphereComponent* CollisionSphere;
	
	UPROPERTY()
	class ATGUnit* TargetUnit;


private:
	// Сохраненные данные атаки
	UPROPERTY()
	class ATGUnit* OwningShooter;
	
	

	bool bWillHit;
	int32 StoredDamage;
	enum EDamageType StoredDamageType;
};