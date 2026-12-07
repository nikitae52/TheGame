// Fill out your copyright notice in the Description page of Project Settings.
#include "TGUnit.h"
#include "Animation/AnimInstance.h"
#include "JRPGPrototype.h"
#include "TGCombatAction_Base.h"
#include "TGPlayerController.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "TGHexGridManager.h"
#include "Kismet/GameplayStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "TGEffect.h"
#include "TGProjectile.h"
#include "TGQuest.h"
#include "Engine/GameInstance.h"

// Sets default values
ATGUnit::ATGUnit()
{
    // Set this actor to call Tick() every frame.
    PrimaryActorTick.bCanEverTick = true;
    
    USceneComponent* DefaultRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));
    RootComponent = DefaultRoot;

    // ТЕПЕРЬ UNIT MESH КРЕПИТСЯ К КОРНЮ (И его можно вращать!)
    UnitMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("UnitMesh"));
    UnitMesh->SetupAttachment(RootComponent);

    HeadMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HeadMesh"));
    HeadMesh->SetupAttachment(UnitMesh, TEXT("neck_01")); // Привязка к шее брони

    // Создаем компоненты лица и крепим их к пивоту головы (без сокетов!)
    HairMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HairMesh"));
    HairMesh->SetupAttachment(HeadMesh);

    BeardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeardMesh"));
    BeardMesh->SetupAttachment(HeadMesh);

    MustacheMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MustacheMesh"));
    MustacheMesh->SetupAttachment(HeadMesh);

    EyebrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EyebrowMesh"));
    EyebrowMesh->SetupAttachment(HeadMesh);
    
    UnitMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    CurrentMovementPoints = Speed; // Використовуємо нову змінну Speed
    
	UnitMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	HeadMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	HeadMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	// 2. Полностью выключаем физику волосам, бороде, усам и бровям 
	// (Они только тратят ресурсы на просчет коллизий, хотя нужны только для визуала)
	HairMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MustacheMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EyebrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	
	
    // ==========================================
    // 1. НАСТРОЙКА ВИДЖЕТА ЗДОРОВЬЯ (Health Bar)
    // ==========================================
    HealthWidgetComp = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthWidgetComp"));
    HealthWidgetComp->SetupAttachment(RootComponent);
    HealthWidgetComp->SetWidgetSpace(EWidgetSpace::Screen); 
    
    // ИСПРАВЛЕНИЕ: Убираем сдвиг по оси X (-50.0f), оставляем только высоту Z!
    HealthWidgetComp->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));   
	
	HealthWidgetComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    
    // ИСПРАВЛЕНИЕ: Запрещаем виджету вращаться вместе с актором
    HealthWidgetComp->SetUsingAbsoluteRotation(true);
    
    // РАЗМЕР: Делаем в два раза короче и тоньше
	HealthWidgetComp->SetDrawAtDesiredSize(true);
	
	HealthWidgetComp->SetPivot(FVector2D(0.5f, 0.0f));

    // ЗАЩИТА: Отключаем коллизию, чтобы клики мышки проходили сквозь полоску!
    HealthWidgetComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    // Встановлюємо базові резисти (0% за замовчуванням)
    DamageResistances.Add(EDamageType::Physical, 0.0f);
    DamageResistances.Add(EDamageType::Fire, 0.0f);
    DamageResistances.Add(EDamageType::Frost, 0.0f);
    DamageResistances.Add(EDamageType::Poison, 0.0f);
    DamageResistances.Add(EDamageType::Arcane, 0.0f);
    DamageResistances.Add(EDamageType::Pure, 0.0f);
    
    // ==========================================
    // 2. НАСТРОЙКА ВИДЖЕТА УРОНА (Damage Preview)
    // ==========================================
    DamagePreviewWidgetComp = CreateDefaultSubobject<UWidgetComponent>(TEXT("DamagePreviewWidgetComp"));
    DamagePreviewWidgetComp->SetupAttachment(RootComponent);
    DamagePreviewWidgetComp->SetWidgetSpace(EWidgetSpace::Screen); 
    
    // ИСПРАВЛЕНИЕ: Поднимаем его выше полоски здоровья (Z = 180.0f вместо 120.0f)
    DamagePreviewWidgetComp->SetRelativeLocation(FVector(0.0f, 0.0f, 250.0f)); 
    
    // ИСПРАВЛЕНИЕ: Запрещаем виджету вращаться вместе с актором
    DamagePreviewWidgetComp->SetUsingAbsoluteRotation(true);
    
    DamagePreviewWidgetComp->SetDrawSize(FVector2D(250.0f, 150.0f)); 
    DamagePreviewWidgetComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    
    // Важно: по умолчанию окно скрыто!
    DamagePreviewWidgetComp->SetVisibility(false);
	
	MainWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MainWeaponMesh"));
	MainWeaponMesh->SetupAttachment(UnitMesh, TEXT("MainWeapon_Socket")); 
	MainWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	RangedWeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RangedWeaponMesh"));
	RangedWeaponMesh->SetupAttachment(UnitMesh, TEXT("MainWeapon_Socket")); // Убедись, что сокет на скелете персонажа называется так же
	RangedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	OffhandWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OffhandWeaponMesh"));
	OffhandWeaponMesh->SetupAttachment(UnitMesh, TEXT("Offhand_Socket")); 
	OffhandWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BackpackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BackpackMesh"));
	BackpackMesh->SetupAttachment(UnitMesh, TEXT("Backpack_Socket")); 
	BackpackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	// Запрещаем декалям гексов и луж красить юнита и его экипировку
	UnitMesh->SetReceivesDecals(false);
	HeadMesh->SetReceivesDecals(false);
	HairMesh->SetReceivesDecals(false);
	BeardMesh->SetReceivesDecals(false);
	MustacheMesh->SetReceivesDecals(false);
	EyebrowMesh->SetReceivesDecals(false);
	MainWeaponMesh->SetReceivesDecals(false);
	RangedWeaponMesh->SetReceivesDecals(false);
	OffhandWeaponMesh->SetReceivesDecals(false);
	BackpackMesh->SetReceivesDecals(false);
	
}

// Called when the game starts or when spawned
void ATGUnit::BeginPlay()
{
	Super::BeginPlay();
	
	InitializeUnitFromData();
	
	// Синхронізуємо стартові значення з максимальними
	UnitCount = MaxUnitCount;
	Health = MaxHealth;
	CurrentMovementPoints = Speed;
	CurrentRetaliations = MaxRetaliations;
	BaseDefenseRating = DefenseRating;
	
	TargetRotation = GetActorRotation();
	
	UpdateSquadVisuals();
	OnUnitCountChanged(UnitCount);
}


void ATGUnit::StartMoving(const TArray<FVector>& PathPoints)
{
	if (PathPoints.Num() > 0)
	{
		CurrentPath = PathPoints;
		CurrentPointIndex = 0;
		bIsMoving = true;
	}
}

// Called every frame
void ATGUnit::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1. ВРАЩЕНИЕ (Каждый боец вращается индивидуально на своем месте!)
	// Вычисляем, куда физически должны смотреть 3D-модели (компенсируя стандартные -90 градусов движка)
	FRotator DesiredMeshRot = TargetRotation;
	DesiredMeshRot.Yaw -= 90.0f; 

	// Вращаем главного бойца
	if (UnitMesh)
	{
		FRotator CurrentRot = UnitMesh->GetComponentRotation();
		if (!CurrentRot.Equals(DesiredMeshRot, 1.0f)) 
		{
			FRotator NewRot = FMath::RInterpTo(CurrentRot, DesiredMeshRot, DeltaTime, RotationSpeed);
			UnitMesh->SetWorldRotation(NewRot);
		}
	}

	// Вращаем дополнительных бойцов
	// Вращаем дополнительных бойцов
	for (FSquadMemberVisual& Member : ExtraSquadVisuals)
	{
		if (Member.BodyMesh)
		{
			FRotator CurrentRot = Member.BodyMesh->GetComponentRotation();
			if (!CurrentRot.Equals(DesiredMeshRot, 1.0f)) 
			{
				FRotator NewRot = FMath::RInterpTo(CurrentRot, DesiredMeshRot, DeltaTime, RotationSpeed);
				Member.BodyMesh->SetWorldRotation(NewRot);
			}
		}
	}

	// === 1.5. ПОЗИЦИОНИРОВАНИЕ С УЧЕТОМ ПОВОРОТА ПИВОТА ===
	if (UnitMesh)
	{
		const int32 CurrentVisibleCount = 1 + ExtraSquadVisuals.Num();
		const float CurrentMeshYawDelta = UnitMesh->GetRelativeRotation().Yaw + 90.0f;
		const FVector RotatedMeshOffset = FRotator(0.0f, CurrentMeshYawDelta, 0.0f).RotateVector(MeshWorldOffset);

		// 1. Главный боец (или одиночная модель)
		const FVector DesiredLeaderOffset = GetFormationOffset(0, CurrentVisibleCount) + RotatedMeshOffset;
		const FVector CurrentLeaderOffset = UnitMesh->GetRelativeLocation();
		if (!CurrentLeaderOffset.Equals(DesiredLeaderOffset, 0.1f))
		{
			if (CurrentVisibleCount == 1)
			{
				UnitMesh->SetRelativeLocation(DesiredLeaderOffset);
			}
			else
			{
				UnitMesh->SetRelativeLocation(FMath::VInterpTo(CurrentLeaderOffset, DesiredLeaderOffset, DeltaTime, 5.0f));
			}
		}

		// 2. Остальные выжившие бойцы (индексы 1..N)
		for (int32 i = 0; i < ExtraSquadVisuals.Num(); ++i)
		{
			if (ExtraSquadVisuals[i].MemberRoot)
			{
				const FVector DesiredMemberOffset = GetFormationOffset(i + 1, CurrentVisibleCount) + RotatedMeshOffset;
				const FVector CurrentMemberOffset = ExtraSquadVisuals[i].MemberRoot->GetRelativeLocation();
				if (!CurrentMemberOffset.Equals(DesiredMemberOffset, 0.5f))
				{
					ExtraSquadVisuals[i].MemberRoot->SetRelativeLocation(
						FMath::VInterpTo(CurrentMemberOffset, DesiredMemberOffset, DeltaTime, 5.0f)
					);
				}
			}
		}
	}

	// 2. ДВИЖЕНИЕ ПО ГЕКСАМ
	if (bIsMoving && CurrentPath.Num() > 0)
	{
		FVector CurrentLoc = GetActorLocation();
		FVector TargetLoc = CurrentPath[CurrentPointIndex];

		// Вычисляем, куда нам нужно смотреть
		FVector MoveDirection = TargetLoc - CurrentLoc;
		MoveDirection.Z = 0.0f; 

		if (!MoveDirection.IsNearlyZero())
		{
			TargetRotation = MoveDirection.Rotation(); // Задаем цель поворота
		}

		// САМОЕ ВАЖНОЕ ПРАВИЛО: Идем только если мы уже смотрим на гекс! (погрешность 2 градуса)
		// Нормализуем углы, чтобы корректно сравнить их (например, -180 и +180)
		float TargetYaw = FRotator::NormalizeAxis(TargetRotation.Yaw - 90.0f);
		float CurrentYaw = FRotator::NormalizeAxis(UnitMesh->GetComponentRotation().Yaw);

		// САМОЕ ВАЖНОЕ ПРАВИЛО: Идем только если мы уже смотрим на гекс! (погрешность 2 градуса)
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw)) <= 2.0f)
		{
			FVector NewLoc = FMath::VInterpConstantTo(CurrentLoc, TargetLoc, DeltaTime, MoveSpeed);
			SetActorLocation(NewLoc);

			// Если дошли до центра промежуточного гекса
			if (FVector::Dist(CurrentLoc, TargetLoc) < 5.0f)
			{
				// === ИСПРАВЛЕНИЕ БАГА 3: ПРОВЕРКА ЛУЖИ ПРИ ТРАНЗИТЕ ===
				AActor* GridActor = UGameplayStatics::GetActorOfClass(GetWorld(), ATGHexGridManager::StaticClass());
				if (ATGHexGridManager* Grid = Cast<ATGHexGridManager>(GridActor))
				{
					FHitResult Hit;
					FVector RayStart = GetActorLocation() + FVector(0, 0, 50.0f);
					FVector RayEnd = RayStart - FVector(0, 0, 500.0f);
					FCollisionQueryParams Params;
					Params.AddIgnoredActor(this);
					
					// Стреляем лучом вниз, чтобы узнать индекс гекса прямо под ногами в данный момент
					if (GetWorld()->LineTraceSingleByChannel(Hit, RayStart, RayEnd, ECC_Visibility, Params))
					{
						if (Cast<UInstancedStaticMeshComponent>(Hit.GetComponent()))
						{
							int32 HitHexIndex = Hit.Item;
							if (HitHexIndex != -1 && HitHexIndex < Grid->HexGridData.Num())
							{
								FHexTileData& Tile = Grid->HexGridData[HitHexIndex];
								
								// Если наступили в лужу с эффектом — немедленно применяем его!
								if (Tile.SurfaceType != EHexSurfaceType::Normal && Tile.SurfaceEffectClasses.Num() > 0)
								{
									for (TSubclassOf<UTGEffect> EffectClass : Tile.SurfaceEffectClasses)
									{
										if (EffectClass)
										{
											ApplyEffect(EffectClass);
										}
									}
								}
							}
						}
					}
				}
				// =======================================================

				CurrentPointIndex++; 
				if (CurrentPointIndex >= CurrentPath.Num())
				{
					bIsMoving = false;
					CurrentPath.Empty();
					CheckSurfaceEffect(); // Финальная проверка на всякий случай
				}
			}
		}
	}
	
	if (bIsPreparingToAttack)
	{
		if (!IsValid(CachedTarget) || !CachedTarget->IsCombatAlive())
		{
			bIsPreparingToAttack = false;
			ApplyCachedDamage();
			return;
		}
		GEngine->AddOnScreenDebugMessage(1, 0.0f, FColor::Yellow, FText::Format(NSLOCTEXT("CombatFeedback", "Turning", "Очікування повороту: поточний кут {0}, цільовий {1}"), GetActorRotation().Yaw, TargetRotation.Yaw).ToString());
		// Проверяем: повернулся ли НАШ юнит И повернулся ли ВРАГ?
		if (IsFacingTargetRotation() && CachedTarget->IsFacingTargetRotation())
		{
			// Оба готовы! Выключаем ожидание
			bIsPreparingToAttack = false;

			// Запускаем анимацию атаки (Лучник натягивает лук, мечник замахивается)
			if (AttackMontage)
			{
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, NSLOCTEXT("CombatFeedback", "TurnComplete", "Крок 2. Поворот завершено, анімацію почато.").ToString());
				
				PlayMontageOnSquad(AttackMontage);
				bAwaitingAttackMontage = IsAttackMontageActive();
			}
			if (!bAwaitingAttackMontage)
			{
				ApplyCachedDamage(); // Фолбек, если анимации нет
			}
		}
	}

	if (bAwaitingAttackMontage && !IsAttackMontageActive())
	{
		bAwaitingAttackMontage = false;
		if (!bAttackDamageDispatched) ApplyCachedDamage();
		else if (bAttackActionComplete) CompleteAction();
	}
}

void ATGUnit::ResetMovementPoints()
{
	CurrentMovementPoints = Speed; 
	bHasWaited = false;
	
	// === ИСПРАВЛЕНИЕ БАГА 2: Сначала обрабатываем активные эффекты ===
	for (int32 i = ActiveEffects.Num() - 1; i >= 0; i--)
	{
		UTGEffect* Effect = ActiveEffects[i];
		Effect->OnTurnStart(this);

		if (Health <= 0) return;

		Effect->CurrentDuration--;
		if (Effect->CurrentDuration <= 0)
		{
			Effect->OnRemoved(this);
			ActiveEffects.RemoveAt(i);
		}
	}

	// А только ПОТОМ проверяем, не стоим ли мы в луже (чтобы не получить двойной урон)
	CheckSurfaceEffect();
}

void ATGUnit::GetPredictedDamageRange(ATGUnit* Target, int32& OutMinDamage, int32& OutMaxDamage)
{
	if (!Target) return;

	// 1. Расчет эффективной защиты с учетом пробития брони
	int32 EffectiveDefense = FMath::Max(0, Target->DefenseRating - ArmorPenetration);
	float AttackDefDifference = (float)(AttackRating - EffectiveDefense);
	float Multiplier = 1.0f;

	// 2. Модификатор разницы Атаки и Защиты
	if (AttackDefDifference > 0)
	{
		Multiplier = 1.0f + FMath::Clamp(AttackDefDifference * 0.05f, 0.0f, 2.0f);
	}
	else if (AttackDefDifference < 0)
	{
		Multiplier = 1.0f - FMath::Clamp(FMath::Abs(AttackDefDifference) * 0.025f, 0.0f, 0.7f);
	}

	// 3. Получение сопротивления физическому урону (дефолтный тип атаки)
	float Resistance = Target->DamageResistances.Contains(EDamageType::Physical) ? Target->DamageResistances[EDamageType::Physical] : 0.0f;

	// 4. Прогнозирование минимального и максимального урона
	int32 EffectiveUnitCount = FMath::Max(1, UnitCount);
	float MinFinal = (float)(MinDamage * EffectiveUnitCount) * Multiplier * (1.0f - Resistance);
	float MaxFinal = (float)(MaxDamage * EffectiveUnitCount) * Multiplier * (1.0f - Resistance);

	// Округляем и гарантируем минимум 1 единицу урону
	OutMinDamage = MinFinal > 0.0f ? FMath::Max(1, FMath::RoundToInt(MinFinal)) : 0;
	OutMaxDamage = MaxFinal > 0.0f ? FMath::Max(1, FMath::RoundToInt(MaxFinal)) : 0;
}

// === ГОЛОВНА БОЙОВА МАТЕМАТИКА ===
bool ATGUnit::UsesMeleeAttack(int32 DistanceToTarget) const
{
	return MeleeCombatAction && (DistanceToTarget <= 1 || !RangedCombatAction);
}

bool ATGUnit::CanRetaliate(int32 DistanceToAttacker) const
{
	return IsCombatAlive() && CurrentRetaliations > 0 && DistanceToAttacker > 0
		&& DistanceToAttacker <= AttackRange && UsesMeleeAttack(DistanceToAttacker);
}

bool ATGUnit::AttackTarget(ATGUnit* Target, int32 DistanceToTarget, EDamageType DamageType, bool bIsRetaliation)
{
	if (!IsCombatAlive() || IsActionInProgress() || !IsValid(Target) || !Target->IsCombatAlive()) return false;
	
	// === ВЫБИРАЕМ ОРУЖИЕ В ЗАВИСИМОСТИ ОТ ДИСТАНЦИИ ===
	if (!bIsRetaliation && DistanceToTarget > 1 && RangedCombatAction)
	{
		ActiveCombatAction = RangedCombatAction;
	}
	else if (MeleeCombatAction)
	{
		ActiveCombatAction = MeleeCombatAction;
	}
	else
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "WrongAttackType", "Боєць не має відповідного типу атаки.").ToString());
		return false;
	}

	// 1. Командуем НАШЕМУ юниту повернуться к врагу
	FVector DirectionToTarget = Target->GetActorLocation() - GetActorLocation();
	DirectionToTarget.Z = 0.0f; 
	if (!DirectionToTarget.IsNearlyZero())
	{
		TargetRotation = DirectionToTarget.Rotation();
	}

	// 2. Командуем ВРАГУ повернуться к нам (готовиться к защите)
	Target->PrepareToDefend(this);

	// 3. Запоминаем данные атаки
	CachedTarget = Target;
	CachedDamageType = DamageType;
	bRetaliationAttack = bIsRetaliation;
	bAttackDamageDispatched = false;
	bAttackActionComplete = false;

	// 4. ВКЛЮЧАЕМ ФАЗУ ОЖИДАНИЯ (Анимацию пока НЕ играем!)
	bIsPreparingToAttack = true; 
	bIsActionInProgress=true;
	return true;
}

void ATGUnit::ApplyCachedDamage()
{
    if (!IsCombatAlive() || !bIsActionInProgress || bIsPreparingToAttack || bAttackDamageDispatched) return;
    bAttackDamageDispatched = true;

    if (!IsValid(CachedTarget) || !CachedTarget->IsCombatAlive())
    {
        CachedTarget = nullptr;
        CompleteAction();
        return;
    }

    if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Orange, NSLOCTEXT("CombatFeedback", "AttackApplied", "Крок 3. Анімація застосувала шкоду.").ToString());
    
    // 1. Проверяем на уклонение (Промах)
	const int32 EffectiveUnitCount = FMath::Max(1, UnitCount);
	int32 HitCount = EffectiveUnitCount;
	bool bIsMiss = false;
	/*
	if (CachedDamageType == EDamageType::Physical)
	{
		HitCount = 0;
		for (int32 i = 0; i < EffectiveUnitCount; ++i)
		{
			if (FMath::FRand() > CachedTarget->DodgeChance) HitCount++;
		}

		if (HitCount == 0)
		{
			bIsMiss = true;
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "Dodge", "УХИЛЕННЯ! Удар не влучив.").ToString());
		}
	}
	*/
    // Переменные для урона объявляем заранее
    float BaseDamage = 0.0f;
    bool bIsCrit = false;
    int32 FinalDamage = 0;

    // 2. Считаем математику урона ТОЛЬКО если это не промах
    if (!bIsMiss)
    {
    	
    	BaseDamage = FMath::RandRange(MinDamage, MaxDamage) * HitCount;

       // Перевірка на Крит
       if (FMath::FRand() <= CritChance)
       {
          BaseDamage *= CritMultiplier;
          bIsCrit = true;
       }

       // Розрахунок Атака проти Захисту
       if (CachedDamageType != EDamageType::Pure) 
       {
          int32 EffectiveDefense = FMath::Max(0, CachedTarget->DefenseRating - ArmorPenetration);
          float AttackDefDifference = (float)(AttackRating - EffectiveDefense);
          float Multiplier = 1.0f;

          if (AttackDefDifference > 0)
          {
             Multiplier = 1.0f + FMath::Clamp(AttackDefDifference * 0.05f, 0.0f, 2.0f);
          }
          else if (AttackDefDifference < 0)
          {
             Multiplier = 1.0f - FMath::Clamp(FMath::Abs(AttackDefDifference) * 0.025f, 0.0f, 0.7f);
          }
          BaseDamage *= Multiplier;
       }

       // Опори (Резисти)
       float Resistance = 0.0f;
       if (CachedTarget->DamageResistances.Contains(CachedDamageType))
       {
          Resistance = CachedTarget->DamageResistances[CachedDamageType];
       }
       
       float FinalDamageFloat = BaseDamage * (1.0f - Resistance);
       FinalDamage = FinalDamageFloat > 0.0f ? FMath::Max(1, FMath::RoundToInt(FinalDamageFloat)) : 0;

       if (GEngine && bIsCrit) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, FText::Format(NSLOCTEXT("CombatFeedback", "Critical", "КРИТИЧНИЙ УДАР! Завдано {0} шкоди."), FinalDamage).ToString());
    }

    // 3. УНИВЕРСАЛЬНАЯ ЛОГИКА НАНЕСЕНИЯ УРОНА (КОМПОНЕНТНАЯ)
    if (ActiveCombatAction)
    {
       ActiveCombatAction->ExecuteAction(this, CachedTarget, FinalDamage, CachedDamageType, bIsMiss);
    }
    else
    {
       // Фолбэк на всякий случай
       if (!bIsMiss) CachedTarget->ReceiveDamage(FinalDamage, CachedDamageType, this);
       CompleteAction(); 
    }

    // Очищаем кэш после атаки
    CachedTarget = nullptr;
}

// Оновлена функція отримання урону (тепер знає про тип урону)
bool ATGUnit::ReceiveDamage(int32 FinalDamage, EDamageType DamageType, ATGUnit* Attacker)
{
	if (Health <= 0 || UnitCount <= 0) return false;

	int32 OldUnitCount = UnitCount;
	int32 TotalHP = GetTotalSquadHealth();
	TotalHP -= FinalDamage;

	// Если урон уничтожил весь отряд
	if (TotalHP <= 0)
	{
		int32 KilledSoldiers = OldUnitCount;
		UnitCount = 0;
		Health = 0;

		OnHealthChanged(0.0f, FLinearColor::Red);
		OnUnitCountChanged(0);

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red, 
				FText::Format(NSLOCTEXT("CombatFeedback", "SquadDestroyed", "Загін отримав {0} шкоди. Загинуло бійців: {1}. Загін знищено!"), FinalDamage, KilledSoldiers).ToString());
		}

		PlayDeath();
		return true;
	}

	// Вычисляем, сколько бойцов выжило и сколько ХП осталось у текущего раненого бойца
	UnitCount = FMath::CeilToInt((float)TotalHP / (float)MaxHealth);
	Health = TotalHP % MaxHealth;
	if (Health == 0) Health = MaxHealth;

	int32 KilledSoldiers = OldUnitCount - UnitCount;

	// Если погибли солдаты — обновляем визуальный строй на гексе и цифру в UI
	if (KilledSoldiers > 0)
	{
		UpdateSquadCasualties(Attacker);
		OnUnitCountChanged(UnitCount);
	}

	// Разворачиваемся к атакующему и играем HitMontage на выживших бойцах
	if (Attacker && Health > 0)
	{
		FVector DirectionToAttacker = Attacker->GetActorLocation() - GetActorLocation();
		DirectionToAttacker.Z = 0.0f;
		if (!DirectionToAttacker.IsNearlyZero())
		{
			TargetRotation = DirectionToAttacker.Rotation();
		}

		if (HitMontage)
		{
			PlayMontageOnSquad(HitMontage);
		}
	}

	// Обновляем полоску здоровья (показываем % здоровья текущего раненого солдата, либо можешь делить TotalHP на MaxUnitCount * MaxHealth)
	float HealthPercent = FMath::Clamp((float)Health / (float)MaxHealth, 0.0f, 1.0f);
	FLinearColor CurrentColor = (HealthPercent > 0.5f) ? FLinearColor::Green : ((HealthPercent > 0.2f) ? FLinearColor::Yellow : FLinearColor::Red);
	OnHealthChanged(HealthPercent, CurrentColor);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.5f, FColor::Red, 
			FText::Format(NSLOCTEXT("CombatFeedback", "SquadDamage", "Шкода: {0} | Загинуло: {1} | У загоні: {2} (здоров’я пораненого: {3}/{4})"),
			FinalDamage, KilledSoldiers, UnitCount, Health, MaxHealth).ToString());
	}

	return false;
}

void ATGUnit::PlayDeath()
{
	// === 1. ПРИНУДИТЕЛЬНАЯ ОСТАНОВКА ДЕЙСТВИЙ ===
	bIsMoving = false;
	bIsActionInProgress = false;
	bIsPreparingToAttack = false;
	bAwaitingAttackMontage = false;
	CachedTarget = nullptr;

	// === 2. ОСВОБОЖДАЕМ КЛЕТКУ НА СЕТКЕ ===
	if (CurrentHexIndex != -1)
	{
		AActor* GridActor = UGameplayStatics::GetActorOfClass(GetWorld(), ATGHexGridManager::StaticClass());
		if (ATGHexGridManager* Grid = Cast<ATGHexGridManager>(GridActor))
		{
			if (Grid->HexGridData.IsValidIndex(CurrentHexIndex) && Grid->HexGridData[CurrentHexIndex].OccupyingUnit == this)
			{
				Grid->HexGridData[CurrentHexIndex].OccupyingUnit = nullptr;
			}
		}
	}

	if (auto* Controller = Cast<ATGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		Controller->OnUnitDefeated(this);
	}

	// === 4. АНИМАЦИЯ ИЛИ УДАЛЕНИЕ ===
	if (DeathMontage && UnitMesh)
	{
		PlayMontageOnSquad(DeathMontage);
	}
	else
	{
		Destroy();
	}
}

void ATGUnit::ApplyEffect(TSubclassOf<UTGEffect> EffectClass)
{
	if (!EffectClass) return;

	UTGEffect* DefaultNewEffect = EffectClass->GetDefaultObject<UTGEffect>();
	if (!DefaultNewEffect) return;

	// === УМНОЕ ОБНОВЛЕНИЕ ЭФФЕКТОВ ===
	for (UTGEffect* ExistingEffect : ActiveEffects)
	{
		// Сравниваем по ИМЕНИ (если оно задано) ИЛИ по точному классу (как запасной вариант)
		if ((ExistingEffect->EffectName == DefaultNewEffect->EffectName && !ExistingEffect->EffectName.IsNone()) || 
			ExistingEffect->GetClass() == EffectClass)
		{
			// Обновляем таймер до максимума!
			// Если на юните висит яд на 3 хода, а он зашел в дым на 1 ход — таймер вернется к 3.
			int32 MaxDuration = FMath::Max(ExistingEffect->BaseDurationRounds, DefaultNewEffect->BaseDurationRounds);
			ExistingEffect->CurrentDuration = MaxDuration; 
			
			return; // Выходим, дубликат не создаем
		}
	}

	// Если эффекта не было - создаем
	UTGEffect* NewEffect = NewObject<UTGEffect>(this, EffectClass);
	NewEffect->CurrentDuration = NewEffect->BaseDurationRounds;
	ActiveEffects.Add(NewEffect);
	NewEffect->OnApplied(this);
}

// Метод, который срабатывает прямо в редакторе UE
void ATGUnit::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Автоматически подтягиваем данные при любом изменении в редакторе
	InitializeUnitFromData();
}

FEffectiveUnitData FUnitDataRow::Resolve(const UWorld* World) const
{
	FEffectiveUnitData Data{AttackRating, MainWeapon, UnitPortrait, {}};
	if (UpgradeWeaponQuestIds.IsEmpty() || !World || !World->IsGameWorld()) return Data;

	const UGameInstance* GameInstance = World->GetGameInstance();
	const UTGQuestSubsystem* Quests = GameInstance ? GameInstance->GetSubsystem<UTGQuestSubsystem>() : nullptr;
	if (!Quests || !UpgradeWeaponQuestIds.ContainsByPredicate([Quests](FName QuestId)
	{
		return Quests->GetQuestStatus(QuestId) == ETGQuestStatus::Completed;
	})) return Data;

	Data.AttackRating = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(AttackRating) + FMath::Max(0, UpgradedAttackBonus), MAX_int32));
	if (UpgradedMainWeapon && !RangedWeapon)
	{
		Data.MainWeapon = UpgradedMainWeapon;
		Data.WeaponCorrection = UpgradedWeaponRelativeTransform;
	}
	if (UpgradedProfilePortrait) Data.Portrait = UpgradedProfilePortrait;
	return Data;
}

UTexture2D* ATGUnit::GetProfilePortrait() const
{
	const FUnitDataRow* Row = UnitDataTable ? UnitDataTable->FindRow<FUnitDataRow>(UnitID, TEXT("Unit profile"), false) : nullptr;
	return Row ? Row->Resolve(GetWorld()).Portrait : nullptr;
}

void ATGUnit::EquipMainWeapon(const FEffectiveUnitData& Data)
{
	if (!MainWeaponMesh) return;

	if (MainWeaponTransformBeforeUpgrade.IsSet())
	{
		MainWeaponMesh->SetRelativeTransform(MainWeaponTransformBeforeUpgrade.GetValue());
		MainWeaponTransformBeforeUpgrade.Reset();
	}
	MainWeaponMesh->SetStaticMesh(Data.MainWeapon);
	if (Data.WeaponCorrection.IsSet())
	{
		MainWeaponTransformBeforeUpgrade = MainWeaponMesh->GetRelativeTransform();
		MainWeaponMesh->SetRelativeTransform(Data.WeaponCorrection.GetValue() * MainWeaponTransformBeforeUpgrade.GetValue());
	}
}

void ATGUnit::InitializeUnitFromData()
{
    if (!UnitDataTable || UnitID.IsNone()) return;

    static const FString ContextString(TEXT("Unit Data Context"));
    FUnitDataRow* Row = UnitDataTable->FindRow<FUnitDataRow>(UnitID, ContextString, true);

    if (Row)
    {
       const FEffectiveUnitData EffectiveData = Row->Resolve(GetWorld());
       // 1. ПРИМЕНЯЕМ ТЕЛО
       if (Row->DefaultMesh && UnitMesh)
       {
          UnitMesh->SetSkeletalMesh(Row->DefaultMesh);
       	  UnitMesh->SetRelativeScale3D(Row->DefaultMeshScale);
       }

       // 2. ПРИМЕНЯЕМ ГОЛОВУ И ВОЛОСЯНОЙ ПОКРОВ
    	if (Row->AppearanceProfiles.Num() > 0 && HeadMesh)
    	{
    		// Выбираем случайный профиль
    		int32 RandomProfileIndex = FMath::RandRange(0, Row->AppearanceProfiles.Num() - 1);
    		FAppearanceProfile SelectedProfile = Row->AppearanceProfiles[RandomProfileIndex];

    		HeadMesh->SetSkeletalMesh(SelectedProfile.HeadMesh);
          
    		// === НОВОЕ ИСПРАВЛЕНИЕ: Применяем координаты и МАСШТАБ из таблицы! ===
    		HeadMesh->SetRelativeTransform(Row->SkeletalHeadTransform);

          // ГЕНЕРИРУЕМ ЕДИНЫЙ ЦВЕТ ДЛЯ ВСЕХ ВОЛОС ЭТОГО ЮНИТА
          TArray<FLinearColor> NaturalHairColors = {
             FLinearColor(0.01f, 0.01f, 0.01f), // Брюнет
             FLinearColor(0.15f, 0.07f, 0.02f), // Шатен
             FLinearColor(0.5f, 0.35f, 0.1f),   // Блондин
             FLinearColor(0.4f, 0.15f, 0.03f),  // Рыжий
             FLinearColor(0.6f, 0.6f, 0.6f)     // Седой
          };
          FLinearColor UnitHairColor = NaturalHairColors[FMath::RandRange(0, NaturalHairColors.Num() - 1)];

          // Обновленная лямбда: принимает указатель на FAttachmentData
          auto ApplyHairAndColor = [&](UStaticMeshComponent* Comp, const FAttachmentData* Attachment)
          {
             if (Attachment && Attachment->Mesh)
             {
                Comp->SetStaticMesh(Attachment->Mesh);
                Comp->SetRelativeTransform(Attachment->RelativeOffset);

                UMaterialInstanceDynamic* DynMat = Comp->CreateAndSetMaterialInstanceDynamic(0);
                if (DynMat)
                {
                   DynMat->SetVectorParameterValue(TEXT("HairColor"), UnitHairColor);
                }
             }
             else
             {
                Comp->SetStaticMesh(nullptr);
                Comp->SetRelativeTransform(FTransform::Identity);
             }
          };

          // 1. ПРИЧЕСКА (С шансом быть лысым)
    		if (SelectedProfile.CompatibleHairs.Num() > 0)
    		{
    			// Убрали +1 из RandRange, чтобы он НИКОГДА не выходил за пределы массива
    			int32 HairIdx = FMath::RandRange(0, SelectedProfile.CompatibleHairs.Num() - 1);
    			ApplyHairAndColor(HairMesh, &SelectedProfile.CompatibleHairs[HairIdx]);
    		}

          // 2. БОРОДА (С шансом быть без бороды)
          if (SelectedProfile.CompatibleBeards.Num() > 0)
          {
             int32 BeardIdx = FMath::RandRange(0, SelectedProfile.CompatibleBeards.Num());
             ApplyHairAndColor(BeardMesh, (BeardIdx < SelectedProfile.CompatibleBeards.Num()) ? &SelectedProfile.CompatibleBeards[BeardIdx] : nullptr);
          }

          // 3. УСЫ (С шансом быть без усов)
          if (SelectedProfile.CompatibleMustaches.Num() > 0)
          {
             int32 MustacheIdx = FMath::RandRange(0, SelectedProfile.CompatibleMustaches.Num());
             ApplyHairAndColor(MustacheMesh, (MustacheIdx < SelectedProfile.CompatibleMustaches.Num()) ? &SelectedProfile.CompatibleMustaches[MustacheIdx] : nullptr);
          }

          // 4. БРОВИ (Всегда присутствуют, рандом от 0 до Num - 1)
          if (SelectedProfile.CompatibleEyebrows.Num() > 0)
          {
             int32 EyebrowIdx = FMath::RandRange(0, SelectedProfile.CompatibleEyebrows.Num() - 1);
             ApplyHairAndColor(EyebrowMesh, &SelectedProfile.CompatibleEyebrows[EyebrowIdx]);
          }
       }

       // 3. ПРИМЕНЯЕМ СТАТЫ ИЗ БАЗЫ
    	
    	MeshWorldOffset = Row->MeshWorldOffset;
       Leadership = Row->Leadership;
       MaxHealth = Row->MaxHealth;
       Health = MaxHealth; 
       Initiative = Row->Initiative;
       Speed = Row->Speed;
       CurrentMovementPoints = Speed; 
       AttackRating = EffectiveData.AttackRating;
       MinDamage = Row->MinDamage;
       MaxDamage = Row->MaxDamage;
       AttackRange = Row->AttackRange;
       ArmorPenetration = Row->ArmorPenetration;
       CritChance = Row->CritChance;
       CritMultiplier = Row->CritMultiplier;
       DefenseRating = Row->DefenseRating;
       BaseDefenseRating = Row->DefenseRating;
       DodgeChance = Row->DodgeChance;
       MaxRetaliations = Row->MaxRetaliations;
       CurrentRetaliations = MaxRetaliations;
       AttackMontage = Row->AttackMontage;
       HitMontage = Row->HitMontage;
       DeathMontage = Row->DeathMontage;
    	
    	MaxVisualSoldiers = Row->MaxVisualSoldiers;
       
       EquipMainWeapon(EffectiveData);
       if (OffhandWeaponMesh) OffhandWeaponMesh->SetStaticMesh(Row->OffhandWeapon);
       if (BackpackMesh) BackpackMesh->SetStaticMesh(Row->BackpackItem);
       
       // Обработка дальнобойного оружия (Лука)
       if (RangedWeaponMesh)
       {
          RangedWeaponMesh->SetSkeletalMesh(Row->RangedWeapon);
          RangedWeaponMesh->AttachToComponent(UnitMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("MainWeapon_Socket"));

          if (Row->RangedWeaponAnimClass)
          {
             RangedWeaponMesh->SetAnimInstanceClass(Row->RangedWeaponAnimClass);
          }
          else
          {
             RangedWeaponMesh->SetAnimInstanceClass(nullptr);
          }

          if (Row->RangedWeapon && MainWeaponMesh)
          {
             MainWeaponMesh->SetStaticMesh(nullptr);
          }
       }

       // --- СТАРАЯ СИСТЕМА (Оставляем для обратной совместимости) ---
       ProjectileClass = Row->ProjectileClass;

       // --- 4. НОВАЯ КОМПОНЕНТНАЯ СИСТЕМА АТАКИ ---
       if (Row->MeleeActionClass)
       {
          MeleeCombatAction = NewObject<UTGCombatAction_Base>(this, Row->MeleeActionClass);
          MeleeCombatAction->RegisterComponent();
       }
       
       if (Row->RangedActionClass)
       {
          RangedCombatAction = NewObject<UTGCombatAction_Base>(this, Row->RangedActionClass);
          RangedCombatAction->RegisterComponent();
       }
    	
    	if (MaxUnitCount <= 1 && Row->DefaultSquadSize > 1)
    	{
    		MaxUnitCount = Row->DefaultSquadSize;
    	}
    	UnitCount = MaxUnitCount;

    	UpdateSquadVisuals();
    	
    }
}
void ATGUnit::ApplyBattleInitialState(int32 InitialCount, int32 WoundedHealth, float FacingYaw)
{
	MaxUnitCount = FMath::Max(1, InitialCount);
	UnitCount = MaxUnitCount;
	Health = WoundedHealth > 0 ? FMath::Clamp(WoundedHealth, 1, MaxHealth) : MaxHealth;
	CurrentMovementPoints = Speed;
	CurrentRetaliations = MaxRetaliations;
	BaseDefenseRating = DefenseRating;
	TargetRotation = FRotator(0.f, FacingYaw, 0.f);
	// Existing movement code stores world facing on the meshes, with a neutral actor root.
	SetActorRotation(FRotator::ZeroRotator);
	if (UnitMesh) UnitMesh->SetRelativeRotation(FRotator(0.f, FacingYaw - 90.f, 0.f));
	UpdateSquadVisuals();
	for (FSquadMemberVisual& Member : ExtraSquadVisuals)
		if (Member.BodyMesh) Member.BodyMesh->SetRelativeRotation(FRotator(0.f, FacingYaw - 90.f, 0.f));
	OnUnitCountChanged(UnitCount);
}

void ATGUnit::PrepareToDefend(ATGUnit* Attacker)
{
	if (Attacker)
	{
		FVector DirectionToAttacker = Attacker->GetActorLocation() - GetActorLocation();
		DirectionToAttacker.Z = 0.0f;
		if (!DirectionToAttacker.IsNearlyZero())
		{
			TargetRotation = DirectionToAttacker.Rotation();
		}
	}
}

bool ATGUnit::IsFacingTargetRotation() const
{
	if (!UnitMesh) return true;

	// Сравниваем реальный угол меша с целевым (учитывая компенсацию в -90)
	float TargetYaw = FRotator::NormalizeAxis(TargetRotation.Yaw - 90.0f);
	float CurrentYaw = FRotator::NormalizeAxis(UnitMesh->GetComponentRotation().Yaw);

	return FMath::Abs(FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw)) <= 2.0f;
}
void ATGUnit::CompleteAction()
{
	bAttackActionComplete = true;
	if (!bAwaitingAttackMontage) bIsActionInProgress = false;
}

void ATGUnit::CompleteMeleeAttack(ATGUnit* Target)
{
	if (!bRetaliationAttack)
	{
		if (auto* Controller = Cast<ATGPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			Controller->QueueRetaliation(this, Target);
		}
	}
	CompleteAction();
}

bool ATGUnit::IsAttackMontageActive() const
{
	const auto IsPlaying = [this](USkeletalMeshComponent* Mesh)
	{
		const UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
		return Anim && Anim->Montage_IsActive(AttackMontage);
	};
	if (IsPlaying(UnitMesh)) return true;
	for (const FSquadMemberVisual& Member : ExtraSquadVisuals)
	{
		if (IsPlaying(Member.BodyMesh)) return true;
	}
	return false;
}
void ATGUnit::CheckSurfaceEffect()
{
	if (Health <= 0) return;

	AActor* GridActor = UGameplayStatics::GetActorOfClass(GetWorld(), ATGHexGridManager::StaticClass());
	if (ATGHexGridManager* Grid = Cast<ATGHexGridManager>(GridActor))
	{
		if (CurrentHexIndex != -1 && CurrentHexIndex < Grid->HexGridData.Num())
		{
			FHexTileData& Tile = Grid->HexGridData[CurrentHexIndex];
			
			// Если мы в луже (и она имеет эффекты)
			if (Tile.SurfaceType != EHexSurfaceType::Normal && Tile.SurfaceEffectClasses.Num() > 0)
			{
				// === ИЗМЕНЕНИЕ ЗДЕСЬ: Перебираем все эффекты в луже и накладываем их ===
				for (TSubclassOf<UTGEffect> EffectClass : Tile.SurfaceEffectClasses)
				{
					if (EffectClass)
					{
						ApplyEffect(EffectClass);
					}
				}
			}
		}
	}
}

int32 ATGUnit::GetTotalSquadHealth() const
{
	if (UnitCount <= 0 || Health <= 0) return 0;
	return (UnitCount - 1) * MaxHealth + Health;
}

int32 ATGUnit::CalculatePredictedDeaths(int32 IncomingDamage) const
{
	if (IncomingDamage <= 0 || UnitCount <= 0) return 0;

	int32 CurrentTotalHP = GetTotalSquadHealth();
	if (IncomingDamage >= CurrentTotalHP)
	{
		return UnitCount; // Погибнет весь отряд
	}

	int32 RemainingTotalHP = CurrentTotalHP - IncomingDamage;
	int32 SurvivingUnits = FMath::CeilToInt((float)RemainingTotalHP / (float)MaxHealth);
	return FMath::Clamp(UnitCount - SurvivingUnits, 0, UnitCount);
}

int32 ATGUnit::GetTargetVisualSoldierCount() const
{
	if (UnitCount <= 0) return 0;
	if (MaxUnitCount <= 1 || MaxVisualSoldiers <= 1) return 1;

	// Если изначальный размер отряда меньше или равен лимиту фигурок (например, 4 из 4) — показываем точное число
	if (MaxUnitCount <= MaxVisualSoldiers)
	{
		return FMath::Clamp(UnitCount, 1, MaxVisualSoldiers);
	}

	// Если в отряде много бойцов (например, 30), считаем пропорционально проценту выживших
	float AliveRatio = (float)UnitCount / (float)MaxUnitCount;
	return FMath::Clamp(FMath::CeilToInt(AliveRatio * (float)MaxVisualSoldiers), 1, MaxVisualSoldiers);
}

FVector ATGUnit::GetFormationOffset(int32 SoldierIndex, int32 TotalVisible) const
{
	const float R = FormationRadius;

	switch (TotalVisible)
	{
	case 1:
		return FVector::ZeroVector; // Один боец стоит строго в центре гекса

	case 2:
		// Двое стоят плечом к плечу
		return (SoldierIndex == 0) ? FVector(0.0f, -R * 0.85f, 0.0f) : FVector(0.0f, R * 0.85f, 0.0f);

	case 3:
		// Треугольник (Клин): командир впереди, двое по бокам сзади
		if (SoldierIndex == 0) return FVector(R * 0.75f, 0.0f, 0.0f);
		if (SoldierIndex == 1) return FVector(-R * 0.65f, -R * 0.9f, 0.0f);
		return FVector(-R * 0.65f, R * 0.9f, 0.0f);

	case 4:
		// Шахматный строй / Ромб в два ряда
		if (SoldierIndex == 0) return FVector(R * 0.7f, -R * 0.95f, 0.0f);  // Передний левый
		if (SoldierIndex == 1) return FVector(R * 0.7f,  R * 0.95f, 0.0f);  // Передний правый
		if (SoldierIndex == 2) return FVector(-R * 0.7f, -R * 0.95f, 0.0f); // Задний левый
		return FVector(-R * 0.7f,  R * 0.95f, 0.0f);

	default: // 5 бойцов — формация "Конверт" (Quincunx)
		if (SoldierIndex == 0) return FVector(0.0f, 0.0f, 0.0f); // Центр
		if (SoldierIndex == 1) return FVector(R * 0.85f, -R * 0.85f, 0.0f);
		if (SoldierIndex == 2) return FVector(R * 0.85f, R * 0.85f, 0.0f);
		if (SoldierIndex == 3) return FVector(-R * 0.85f, -R * 0.85f, 0.0f);
		return FVector(-R * 0.85f, R * 0.85f, 0.0f);
	}
}
static void DestroyProjectilesAttachedTo(USceneComponent* Root)
{
	if (!IsValid(Root)) return;

	TArray<USceneComponent*> Descendants;
	Root->GetChildrenComponents(true, Descendants);

	TArray<AActor*> Arrows;
	for (USceneComponent* Comp : Descendants)
	{
		if (Comp)
		{
			if (ATGProjectile* Arrow = Cast<ATGProjectile>(Comp->GetOwner()))
			{
				Arrows.AddUnique(Arrow);
			}
		}
	}

	for (AActor* Arrow : Arrows)
	{
		Arrow->Destroy();
	}
}
void ATGUnit::UpdateSquadVisuals()
{
	if (!UnitMesh) return;

	// 1. Удаляем старые динамические компоненты дополнительных солдат
	for (FSquadMemberVisual& Member : ExtraSquadVisuals)
	{
		if (Member.RangedWeaponMesh) Member.RangedWeaponMesh->DestroyComponent();
		if (Member.BackpackMesh) Member.BackpackMesh->DestroyComponent();
		if (Member.OffhandWeaponMesh) Member.OffhandWeaponMesh->DestroyComponent();
		if (Member.MainWeaponMesh) Member.MainWeaponMesh->DestroyComponent();
		if (Member.EyebrowMesh) Member.EyebrowMesh->DestroyComponent();
		if (Member.MustacheMesh) Member.MustacheMesh->DestroyComponent();
		if (Member.BeardMesh) Member.BeardMesh->DestroyComponent();
		if (Member.HairMesh) Member.HairMesh->DestroyComponent();
		if (Member.HeadMesh) Member.HeadMesh->DestroyComponent();
		if (Member.BodyMesh) Member.BodyMesh->DestroyComponent();
		if (Member.MemberRoot) Member.MemberRoot->DestroyComponent();
	}
	ExtraSquadVisuals.Empty();

	int32 VisibleCount = GetTargetVisualSoldierCount();
	if (VisibleCount <= 0) return;

	// === ИСПРАВЛЕНИЕ: Берем чистый масштаб строго из Базы Данных, чтобы избежать двойного сжатия! ===
	FVector BaseScale = FVector(1.0f);
	if (UnitDataTable && !UnitID.IsNone())
	{
		static const FString ContextString(TEXT("Scale Context"));
		if (FUnitDataRow* Row = UnitDataTable->FindRow<FUnitDataRow>(UnitID, ContextString, false))
		{
			BaseScale = Row->DefaultMeshScale;
		}
	}
	
	// Если на гексе стоит больше 1 фигурки, умножаем чистый базовый масштаб на SquadMemberScale
	FVector FinalScale = (VisibleCount > 1) ? (BaseScale * SquadMemberScale) : BaseScale;

	const float CurrentMeshYawDelta = UnitMesh->GetRelativeRotation().Yaw + 90.0f;
	const FVector RotatedMeshOffset = FRotator(0.0f, CurrentMeshYawDelta, 0.0f).RotateVector(MeshWorldOffset);

	// 2. Позиционируем главного бойца
	UnitMesh->SetRelativeLocation(GetFormationOffset(0, VisibleCount) + RotatedMeshOffset);
	UnitMesh->SetRelativeScale3D(FinalScale);

	if (VisibleCount == 1) return;

	// Получаем данные из таблицы для генерации уникальных лиц остальных солдат в отряде
	FUnitDataRow* Row = nullptr;
	if (UnitDataTable && !UnitID.IsNone())
	{
		static const FString ContextString(TEXT("Squad Visual Context"));
		Row = UnitDataTable->FindRow<FUnitDataRow>(UnitID, ContextString, false);
	}

	TArray<FLinearColor> NaturalHairColors = {
		FLinearColor(0.01f, 0.01f, 0.01f),
		FLinearColor(0.15f, 0.07f, 0.02f),
		FLinearColor(0.5f, 0.35f, 0.1f),
		FLinearColor(0.4f, 0.15f, 0.03f),
		FLinearColor(0.6f, 0.6f, 0.6f)
	};

	// 3. Создаем дополнительных бойцов (от 1 до VisibleCount - 1)
	for (int32 i = 1; i < VisibleCount; i++)
	{
		FSquadMemberVisual NewMember;

		NewMember.MemberRoot = NewObject<USceneComponent>(this);
		NewMember.MemberRoot->SetupAttachment(RootComponent);
		NewMember.MemberRoot->SetRelativeLocation(GetFormationOffset(i, VisibleCount) + RotatedMeshOffset);
		NewMember.MemberRoot->SetRelativeScale3D(FinalScale);
		NewMember.MemberRoot->RegisterComponent();

		// Тело
		NewMember.BodyMesh = NewObject<USkeletalMeshComponent>(this);
		NewMember.BodyMesh->SetupAttachment(NewMember.MemberRoot);
		NewMember.BodyMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, UnitMesh->GetRelativeRotation());
		NewMember.BodyMesh->SetSkeletalMesh(UnitMesh->GetSkeletalMeshAsset());
		NewMember.BodyMesh->SetAnimInstanceClass(UnitMesh->GetAnimClass());
		
		// === ИСПРАВЛЕНИЕ: Включаем хитбоксы для дополнительных бойцов ===
		NewMember.BodyMesh->SetCollisionObjectType(UnitMesh->GetCollisionObjectType());
		NewMember.BodyMesh->SetCollisionResponseToChannels(UnitMesh->GetCollisionResponseToChannels());
		NewMember.BodyMesh->SetCollisionEnabled(UnitMesh->GetCollisionEnabled());
		NewMember.BodyMesh->SetPhysicsAsset(UnitMesh->GetPhysicsAsset());
		// ================================================================
		
		NewMember.BodyMesh->SetReceivesDecals(false); 
		NewMember.BodyMesh->RegisterComponent();

		// Голова
		NewMember.HeadMesh = NewObject<USkeletalMeshComponent>(this);
		NewMember.HeadMesh->SetupAttachment(NewMember.BodyMesh, TEXT("neck_01"));
		
		if (HeadMesh)
		{
			// === ВАЖНО: Эта строчка копирует не только координаты, но и SCALE головы командира! ===
			NewMember.HeadMesh->SetRelativeTransform(HeadMesh->GetRelativeTransform());
		}
		
		NewMember.HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NewMember.HeadMesh->SetReceivesDecals(false);
		NewMember.HeadMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		NewMember.HeadMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

		if (Row && Row->AppearanceProfiles.Num() > 0)
		{
			int32 ProfileIdx = FMath::RandRange(0, Row->AppearanceProfiles.Num() - 1);
			const FAppearanceProfile& Profile = Row->AppearanceProfiles[ProfileIdx];
			NewMember.HeadMesh->SetSkeletalMesh(Profile.HeadMesh);
			NewMember.HeadMesh->RegisterComponent();

			FLinearColor HairColor = NaturalHairColors[FMath::RandRange(0, NaturalHairColors.Num() - 1)];

			auto SpawnHairPart = [&](const TArray<FAttachmentData>& List, bool bAllowBald) -> UStaticMeshComponent*
			{
				if (List.Num() == 0) return nullptr;
				int32 Idx = FMath::RandRange(0, bAllowBald ? List.Num() : List.Num() - 1);
				if (Idx >= List.Num() || !List[Idx].Mesh) return nullptr;

				UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
				Comp->SetupAttachment(NewMember.HeadMesh);
				Comp->SetStaticMesh(List[Idx].Mesh);
				Comp->SetRelativeTransform(List[Idx].RelativeOffset);
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Comp->SetReceivesDecals(false);
				Comp->RegisterComponent();

				if (UMaterialInstanceDynamic* DynMat = Comp->CreateAndSetMaterialInstanceDynamic(0))
				{
					DynMat->SetVectorParameterValue(TEXT("HairColor"), HairColor);
				}
				return Comp;
			};

			NewMember.HairMesh = SpawnHairPart(Profile.CompatibleHairs, false);
			NewMember.BeardMesh = SpawnHairPart(Profile.CompatibleBeards, true);
			NewMember.MustacheMesh = SpawnHairPart(Profile.CompatibleMustaches, true);
			NewMember.EyebrowMesh = SpawnHairPart(Profile.CompatibleEyebrows, false);
		}
		else
		{
			NewMember.HeadMesh->SetSkeletalMesh(HeadMesh ? HeadMesh->GetSkeletalMeshAsset() : nullptr);
			NewMember.HeadMesh->RegisterComponent();
		}

		// Экипировка (копируем оружие у лидера отряда)
		auto CloneWeaponStatic = [&](UStaticMeshComponent* SourceComp, FName SocketName) -> UStaticMeshComponent*
		{
			if (!SourceComp || !SourceComp->GetStaticMesh()) return nullptr;
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
			Comp->SetupAttachment(NewMember.BodyMesh, SocketName);
			Comp->SetStaticMesh(SourceComp->GetStaticMesh());
			Comp->SetRelativeTransform(SourceComp->GetRelativeTransform());
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetReceivesDecals(false);
			Comp->RegisterComponent();
			return Comp;
		};

		NewMember.MainWeaponMesh = CloneWeaponStatic(MainWeaponMesh, TEXT("MainWeapon_Socket"));
		NewMember.OffhandWeaponMesh = CloneWeaponStatic(OffhandWeaponMesh, TEXT("Offhand_Socket"));
		NewMember.BackpackMesh = CloneWeaponStatic(BackpackMesh, TEXT("Backpack_Socket"));

		if (RangedWeaponMesh && RangedWeaponMesh->GetSkeletalMeshAsset())
		{
			NewMember.RangedWeaponMesh = NewObject<USkeletalMeshComponent>(this);
			NewMember.RangedWeaponMesh->SetupAttachment(NewMember.BodyMesh, TEXT("MainWeapon_Socket"));
			NewMember.RangedWeaponMesh->SetRelativeTransform(RangedWeaponMesh->GetRelativeTransform()); // <-- На всякий случай копируем и трансформ лука
			NewMember.RangedWeaponMesh->SetSkeletalMesh(RangedWeaponMesh->GetSkeletalMeshAsset());
			NewMember.RangedWeaponMesh->SetAnimInstanceClass(RangedWeaponMesh->GetAnimClass());
			NewMember.RangedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			NewMember.RangedWeaponMesh->SetReceivesDecals(false);
			NewMember.RangedWeaponMesh->RegisterComponent();
		}

		ExtraSquadVisuals.Add(NewMember);
	}
}

void ATGUnit::PlayMontageOnSquad(UAnimMontage* MontageToPlay)
{
	if (!MontageToPlay) return;

	// 1. Запускаем на главном бойце
	if (UnitMesh)
	{
		if (UAnimInstance* AnimInst = UnitMesh->GetAnimInstance())
		{
			AnimInst->Montage_Play(MontageToPlay, 1.0f);
		}
	}

	// 2. Запускаем на всех остальных живых бойцах в строю (с микро-разбросом скорости, чтобы выглядело живо!)
	for (const FSquadMemberVisual& Member : ExtraSquadVisuals)
	{
		if (Member.BodyMesh)
		{
			if (UAnimInstance* AnimInst = Member.BodyMesh->GetAnimInstance())
			{
				float RandomPlayRate = FMath::FRandRange(0.92f, 1.08f);
				AnimInst->Montage_Play(MontageToPlay, RandomPlayRate);
			}
		}
	}
}
void ATGUnit::UpdateSquadCasualties(ATGUnit* Attacker)
{
	int32 TargetVisible = GetTargetVisualSoldierCount();

	// Пока количество живых моделей больше, чем должно быть
	while (1 + ExtraSquadVisuals.Num() > TargetVisible && ExtraSquadVisuals.Num() > 0)
	{
		// По умолчанию убиваем заднего
		int32 DeadIdx = ExtraSquadVisuals.Num() - 1;

		// НО если мы знаем, кто по нам выстрелил/ударил:
		if (Attacker)
		{
			float MinDist = MAX_FLT;
			
			// Перебираем всех дополнительных бойцов
			for (int32 i = 0; i < ExtraSquadVisuals.Num(); ++i)
			{
				if (ExtraSquadVisuals[i].MemberRoot)
				{
					// Вычисляем расстояние от конкретного солдата до врага
					float Dist = FVector::DistSquared(ExtraSquadVisuals[i].MemberRoot->GetComponentLocation(), Attacker->GetActorLocation());
					
					// Находим того, кто стоит ближе всего к летящим стрелам!
					if (Dist < MinDist)
					{
						MinDist = Dist;
						DeadIdx = i; // Назначаем его смертником
					}
				}
			}
		}

		// Берем найденного бойца и удаляем его из массива выживших
		FSquadMemberVisual DeadMember = ExtraSquadVisuals[DeadIdx];
		ExtraSquadVisuals.RemoveAt(DeadIdx);

		float DeathAnimDuration = 0.0f;
		if (DeathMontage && DeadMember.BodyMesh)
		{
			if (UAnimInstance* AnimInst = DeadMember.BodyMesh->GetAnimInstance())
			{
				DeathAnimDuration = AnimInst->Montage_Play(DeathMontage, 1.0f);
			}
		}

		if (DeathAnimDuration > 0.0f && GetWorld())
		{
			FTimerHandle CleanupTimer;
			GetWorld()->GetTimerManager().SetTimer(CleanupTimer, [DeadMember]()
			{	
				DestroyProjectilesAttachedTo(DeadMember.MemberRoot); 
				if (DeadMember.RangedWeaponMesh) DeadMember.RangedWeaponMesh->DestroyComponent();
				if (DeadMember.BackpackMesh) DeadMember.BackpackMesh->DestroyComponent();
				if (DeadMember.OffhandWeaponMesh) DeadMember.OffhandWeaponMesh->DestroyComponent();
				if (DeadMember.MainWeaponMesh) DeadMember.MainWeaponMesh->DestroyComponent();
				if (DeadMember.EyebrowMesh) DeadMember.EyebrowMesh->DestroyComponent();
				if (DeadMember.MustacheMesh) DeadMember.MustacheMesh->DestroyComponent();
				if (DeadMember.BeardMesh) DeadMember.BeardMesh->DestroyComponent();
				if (DeadMember.HairMesh) DeadMember.HairMesh->DestroyComponent();
				if (DeadMember.HeadMesh) DeadMember.HeadMesh->DestroyComponent();
				if (DeadMember.BodyMesh) DeadMember.BodyMesh->DestroyComponent();
				if (DeadMember.MemberRoot) DeadMember.MemberRoot->DestroyComponent();
			}, FMath::Max(0.5f, DeathAnimDuration - 0.15f), false);
		}
		else
		{
			DestroyProjectilesAttachedTo(DeadMember.MemberRoot);   
            // ... (здесь остается твой старый код мгновенного удаления компонентов) ...
			if (DeadMember.RangedWeaponMesh) DeadMember.RangedWeaponMesh->DestroyComponent();
			if (DeadMember.BackpackMesh) DeadMember.BackpackMesh->DestroyComponent();
			if (DeadMember.OffhandWeaponMesh) DeadMember.OffhandWeaponMesh->DestroyComponent();
			if (DeadMember.MainWeaponMesh) DeadMember.MainWeaponMesh->DestroyComponent();
			if (DeadMember.EyebrowMesh) DeadMember.EyebrowMesh->DestroyComponent();
			if (DeadMember.MustacheMesh) DeadMember.MustacheMesh->DestroyComponent();
			if (DeadMember.BeardMesh) DeadMember.BeardMesh->DestroyComponent();
			if (DeadMember.HairMesh) DeadMember.HairMesh->DestroyComponent();
			if (DeadMember.HeadMesh) DeadMember.HeadMesh->DestroyComponent();
			if (DeadMember.BodyMesh) DeadMember.BodyMesh->DestroyComponent();
			if (DeadMember.MemberRoot) DeadMember.MemberRoot->DestroyComponent();
		}
	}
}
TArray<FVector> ATGUnit::GetSquadMuzzleLocations(FName SocketName) const
{
	TArray<FVector> Locations;

	// 1. Точка вылета у главного бойца (командира)
	if (UnitMesh)
	{
		if (UnitMesh->DoesSocketExist(SocketName))
		{
			Locations.Add(UnitMesh->GetSocketLocation(SocketName));
		}
		else
		{
			Locations.Add(UnitMesh->GetComponentLocation() + FVector(0.0f, 0.0f, 70.0f)); // Заглушка, если сокета нет
		}
	}

	// 2. Точки вылета у всех живых дополнительных бойцов в отряде
	for (const FSquadMemberVisual& Member : ExtraSquadVisuals)
	{
		if (Member.BodyMesh)
		{
			if (Member.BodyMesh->DoesSocketExist(SocketName))
			{
				Locations.Add(Member.BodyMesh->GetSocketLocation(SocketName));
			}
			else
			{
				Locations.Add(Member.BodyMesh->GetComponentLocation() + FVector(0.0f, 0.0f, 70.0f));
			}
		}
	}

	return Locations;
}
USkeletalMeshComponent* ATGUnit::GetRandomSquadBodyMesh() const
{
	TArray<USkeletalMeshComponent*> Bodies;
	if (UnitMesh) Bodies.Add(UnitMesh);

	for (const FSquadMemberVisual& Member : ExtraSquadVisuals)
	{
		if (Member.BodyMesh) Bodies.Add(Member.BodyMesh);
	}

	if (Bodies.Num() == 0) return nullptr;
	return Bodies[FMath::RandRange(0, Bodies.Num() - 1)];
}
