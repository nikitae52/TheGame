#include "TGProjectile.h"
#include "TGUnit.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SphereComponent.h"

ATGProjectile::ATGProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	// 1. Создаем математический наконечник (Корневой компонент)
	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(2.0f); // Размер наконечника - всего 2 единицы!
	CollisionSphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CollisionSphere->SetNotifyRigidBodyCollision(true); // Включаем генерацию Hit
	RootComponent = CollisionSphere;

	// 2. Меш стрелы теперь ПРОСТО ДЕКОРАЦИЯ. Он привязан к сфере.
	ProjectileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProjectileMesh"));
	ProjectileMesh->SetupAttachment(RootComponent);
	ProjectileMesh->SetCollisionProfileName(TEXT("NoCollision")); // Выключаем ему коллизию полностью!

	// 3. Компонент полета
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->bAutoActivate = false; 
	ProjectileMovement->bRotationFollowsVelocity = true; 
	
	if (ProjectileMesh)
	{
		ProjectileMesh->SetReceivesDecals(false);
	}
}

void ATGProjectile::BeginPlay()
{
	Super::BeginPlay();
	
	// ВАЖНО: Теперь мы слушаем удары от СФЕРЫ-НАКОНЕЧНИКА, а не от меша!
	CollisionSphere->OnComponentHit.AddDynamic(this, &ATGProjectile::OnHit);
}

void ATGProjectile::FireAtTarget(ATGUnit* Shooter, ATGUnit* Target, bool bIsHit, int32 Damage, EDamageType DamageType)
{
	OwningShooter = Shooter;
	TargetUnit = Target;
	bWillHit = bIsHit;
	StoredDamage = Damage;
	StoredDamageType = DamageType;

	if (!Target) return;

	// === ИСПРАВЛЕНИЕ 1.2: Жестко запрещаем сфере сталкиваться со стрелком в полете ===
	if (Shooter)
	{
		CollisionSphere->IgnoreActorWhenMoving(Shooter, true);
	}

	FVector StartLocation = GetActorLocation();
	FVector EndLocation;
	
	USkeletalMeshComponent* TargetMesh = Target->GetRandomSquadBodyMesh();
	if (!TargetMesh) TargetMesh = Target->UnitMesh;

	// === УМНОЕ ПРИЦЕЛИВАНИЕ ===
	if (bIsHit && TargetMesh)
	{
		struct FBoneLine { FName StartBone; FName EndBone; };
		
		// === ИСПРАВЛЕНИЕ 2: Убираем ступни, добавляем больше вероятности попадания в грудь ===
		TArray<FBoneLine> HitZones = {
			{TEXT("pelvis"), TEXT("spine_03")},       // Низ торса / Живот
			{TEXT("pelvis"), TEXT("spine_03")},       
			{TEXT("spine_03"), TEXT("neck_01")},      // Верх торса / Грудь (самая убедительная зона)
			{TEXT("spine_03"), TEXT("neck_01")},      // Дублируем для повышения шанса попадания
			{TEXT("spine_03"), TEXT("neck_01")},      
			{TEXT("thigh_l"), TEXT("calf_l")},        // Левое бедро (от таза до колена)
			{TEXT("thigh_r"), TEXT("calf_r")},        // Правое бедро
			{TEXT("upperarm_l"), TEXT("lowerarm_l")}, // Левое плечо
			{TEXT("upperarm_r"), TEXT("lowerarm_r")}  // Правое плечо
		};

		FBoneLine SelectedZone = HitZones[FMath::RandRange(0, HitZones.Num() - 1)];

		FVector PointA = TargetMesh->GetSocketLocation(SelectedZone.StartBone);
		FVector PointB = TargetMesh->GetSocketLocation(SelectedZone.EndBone);

		EndLocation = FMath::Lerp(PointA, PointB, FMath::FRand());

		// Чуть-чуть уменьшили разброс (с 20 до 15), чтобы стрела чаще била ближе к центру кости
		EndLocation.X += FMath::RandRange(-15.0f, 15.0f);
		EndLocation.Y += FMath::RandRange(-15.0f, 15.0f);
	}
	else
	{
		// ПРОМАХ 
		EndLocation = TargetMesh ? TargetMesh->GetComponentLocation() : Target->GetActorLocation();
		EndLocation.X += FMath::RandRange(-150.0f, 150.0f);
		EndLocation.Y += FMath::RandRange(-150.0f, 150.0f);
		EndLocation.Z -= FMath::RandRange(10.0f, 50.0f); 
	}

	FVector LaunchVelocity;
	
	bool bSuccess = UGameplayStatics::SuggestProjectileVelocity(
		this,
		LaunchVelocity,
		StartLocation,
		EndLocation,
		FlightSpeed, 
		false,
		0.0f,
		0.0f,
		ESuggestProjVelocityTraceOption::DoNotTrace
	);

	if (bSuccess)
	{
		ProjectileMovement->Velocity = LaunchVelocity;
		ProjectileMovement->Activate();
	}
	else if (ActorHasTag(TEXT("MainArrow")))
	{
		// Страховка: если траекторию рассчитать не удалось, не даём игре зависнуть
		if (bWillHit && StoredDamage > 0 && IsValid(TargetUnit))
		{
			TargetUnit->ReceiveDamage(StoredDamage, StoredDamageType, OwningShooter);
		}
		if (OwningShooter) OwningShooter->CompleteAction();
		Destroy();
	}
}

void ATGProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// === ИСПРАВЛЕНИЕ 1: Страховка нулевого кадра ===
	// Добавляем проверку на GetOwner(), так как в момент спавна OwningShooter еще может быть nullptr
	if (OtherActor == OwningShooter || OtherActor == GetOwner()) return; 

	// 1. Останавливаем полет и выключаем физику сферы
	ProjectileMovement->StopMovementImmediately();
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision); 

	// === РЕШЕНИЕ 1 И 2: Анимации и Глубина ===
	AttachToComponent(OtherComp, FAttachmentTransformRules::KeepWorldTransform, Hit.BoneName);

	// Проталкиваем стрелу вперед по её оси полета на 15 единиц
	AddActorLocalOffset(FVector(15.0f, 0.0f, 0.0f));

	// === РЕШЕНИЕ 3: Исчезновение ===
	if (OtherActor)
	{
		OtherActor->OnDestroyed.AddDynamic(this, &ATGProjectile::OnTargetDestroyed);
	}

	// 3. Наносим урон
	if (bWillHit && StoredDamage > 0 && IsValid(TargetUnit))
	{
		TargetUnit->ReceiveDamage(StoredDamage, StoredDamageType, OwningShooter);
	}

	// 4. Завершаем действие только по главной стреле
	if (OwningShooter && ActorHasTag(TEXT("MainArrow")))
	{
		OwningShooter->CompleteAction();
	}
}
void ATGProjectile::OnTargetDestroyed(AActor* DestroyedActor)
{
	// Если труп врага удалился из игры, стрела удаляется вместе с ним!
	Destroy(); 
}