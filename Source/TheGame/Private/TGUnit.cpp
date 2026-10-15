// Fill out your copyright notice in the Description page of Project Settings.
#include "TGUnit.h"
#include "TGCombatAction_Base.h"
#include "TGPlayerController.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "TGHexGridManager.h"
#include "Kismet/GameplayStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "TGEffect.h"
#include "TGProjectile.h"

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
    HealthWidgetComp->SetDrawSize(FVector2D(50.0f, 10.0f)); 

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
	
	
}

// Called when the game starts or when spawned
void ATGUnit::BeginPlay()
{
	Super::BeginPlay();
	
	// Синхронізуємо стартові значення з максимальними
	Health = MaxHealth;
	CurrentMovementPoints = Speed;
	CurrentRetaliations = MaxRetaliations;
	BaseDefenseRating = DefenseRating;
	
	TargetRotation = GetActorRotation();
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

	// 1. ВРАЩЕНИЕ (Крутимся всегда, когда нужно)
	FRotator CurrentRot = GetActorRotation();
	if (!CurrentRot.Equals(TargetRotation, 1.0f)) 
	{
		FRotator NewRot = FMath::RInterpTo(CurrentRot, TargetRotation, DeltaTime, RotationSpeed);
		SetActorRotation(NewRot);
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
		if (FMath::IsNearlyEqual(CurrentRot.Yaw, TargetRotation.Yaw, 2.0f))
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
	
	if (bIsPreparingToAttack && CachedTarget)
	{
		GEngine->AddOnScreenDebugMessage(1, 0.0f, FColor::Yellow, FString::Printf(TEXT("ОЖИДАНИЕ ПОВОРОТА: Мой угол %.1f, Нужный угол %.1f"), GetActorRotation().Yaw, TargetRotation.Yaw));
		// Проверяем: повернулся ли НАШ юнит И повернулся ли ВРАГ?
		if (IsFacingTargetRotation() && CachedTarget->IsFacingTargetRotation())
		{
			// Оба готовы! Выключаем ожидание
			bIsPreparingToAttack = false;

			// Запускаем анимацию атаки (Лучник натягивает лук, мечник замахивается)
			if (AttackMontage && UnitMesh)
			{
				GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("ШАГ 2: Поворот завершен, Монтаж запущен!"));
				
				UAnimInstance* AnimInstance = UnitMesh->GetAnimInstance();
				if (AnimInstance)
				{
					AnimInstance->Montage_Play(AttackMontage, 1.0f);
				}
			}
			else
			{
				ApplyCachedDamage(); // Фолбек, если анимации нет
			}
		}
	}
}

void ATGUnit::ResetMovementPoints()
{
	CurrentMovementPoints = Speed; 
	CurrentRetaliations = MaxRetaliations;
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
	float MinFinal = (float)MinDamage * Multiplier * (1.0f - Resistance);
	float MaxFinal = (float)MaxDamage * Multiplier * (1.0f - Resistance);

	// Округляем и гарантируем минимум 1 единицу урону
	OutMinDamage = MinFinal > 0.0f ? FMath::Max(1, FMath::RoundToInt(MinFinal)) : 0;
	OutMaxDamage = MaxFinal > 0.0f ? FMath::Max(1, FMath::RoundToInt(MaxFinal)) : 0;
}

// === ГОЛОВНА БОЙОВА МАТЕМАТИКА ===
bool ATGUnit::AttackTarget(ATGUnit* Target, int32 DistanceToTarget, EDamageType DamageType)
{
	if (!Target || Target->Health <= 0) return false;
	
	// === ВЫБИРАЕМ ОРУЖИЕ В ЗАВИСИМОСТИ ОТ ДИСТАНЦИИ ===
	if (DistanceToTarget > 1 && RangedCombatAction)
	{
		ActiveCombatAction = RangedCombatAction;
	}
	else if (MeleeCombatAction)
	{
		ActiveCombatAction = MeleeCombatAction;
	}
	else
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("У юнита нет подходящего типа атаки!"));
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

	// 4. ВКЛЮЧАЕМ ФАЗУ ОЖИДАНИЯ (Анимацию пока НЕ играем!)
	bIsPreparingToAttack = true; 
	bIsActionInProgress=true;
	return false;
}

void ATGUnit::ApplyCachedDamage()
{
    if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Orange, TEXT("ШАГ 3: ApplyCachedDamage Вызван из анимации!"));
    
    if (!CachedTarget || CachedTarget->Health <= 0) return;

    // 1. Проверяем на уклонение (Промах)
    bool bIsMiss = false;
    if (CachedDamageType == EDamageType::Physical && FMath::FRand() <= CachedTarget->DodgeChance)
    {
       bIsMiss = true;
       if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, TEXT("УХИЛЕННЯ! Промах!"));
    }

    // Переменные для урона объявляем заранее
    float BaseDamage = 0.0f;
    bool bIsCrit = false;
    int32 FinalDamage = 0;

    // 2. Считаем математику урона ТОЛЬКО если это не промах
    if (!bIsMiss)
    {
       BaseDamage = FMath::RandRange(MinDamage, MaxDamage);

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

       if (GEngine && bIsCrit) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, FString::Printf(TEXT("КРИТИЧНИЙ УДАР! Нанесено %d урону!"), FinalDamage));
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
	if (Health <= 0) return false;

	Health -= FinalDamage;

	// Если мы выжили после удара — плавно разворачиваемся лицом к нападающему
	if (Attacker && Health > 0)
	{
		FVector DirectionToAttacker = Attacker->GetActorLocation() - GetActorLocation();
		DirectionToAttacker.Z = 0.0f;
		if (!DirectionToAttacker.IsNearlyZero())
		{
			// Задаем цель для поворота
			TargetRotation = DirectionToAttacker.Rotation();
		}

		// Проигрываем анимацию получения урона (Hit Reaction)
		if (HitMontage && UnitMesh)
		{
			UAnimInstance* AnimInstance = UnitMesh->GetAnimInstance();
			if (AnimInstance)
			{
				AnimInstance->Montage_Play(HitMontage, 1.0f);
			}
		}
	}
	
	float HealthPercent = FMath::Clamp((float)Health / (float)MaxHealth, 0.0f, 1.0f);
	
	FLinearColor CurrentColor;
	if (HealthPercent > 0.5f) CurrentColor = FLinearColor::Green;
	else if (HealthPercent > 0.2f) CurrentColor = FLinearColor::Yellow;
	else CurrentColor = FLinearColor::Red;
	
	OnHealthChanged(HealthPercent, CurrentColor);

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, FString::Printf(TEXT("Юнит получил %d урона! Осталось HP: %d"), FinalDamage, Health));

	if (Health <= 0)
	{
		PlayDeath(); // Запускаем красивую смерть вместо мгновенного удаления
		return true; 
	}
	return false;
}

void ATGUnit::PlayDeath()
{
	// === 1. ПРИНУДИТЕЛЬНАЯ ОСТАНОВКА ДЕЙСТВИЙ ===
	bIsMoving = false;
	bIsActionInProgress = false;
	bIsPreparingToAttack = false;

	// === 2. ОСВОБОЖДАЕМ КЛЕТКУ НА СЕТКЕ ===
	if (CurrentHexIndex != -1)
	{
		AActor* GridActor = UGameplayStatics::GetActorOfClass(GetWorld(), ATGHexGridManager::StaticClass());
		if (ATGHexGridManager* Grid = Cast<ATGHexGridManager>(GridActor))
		{
			if (CurrentHexIndex < Grid->HexGridData.Num())
			{
				Grid->HexGridData[CurrentHexIndex].OccupyingUnit = nullptr;
			}
		}
	}

	// === 3. УВЕДОМЛЯЕМ КОНТРОЛЛЕР И ПЕРЕДАЕМ ХОД ===
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if (ATGPlayerController* TGController = Cast<ATGPlayerController>(PC))
		{
			// Убираем мертвеца из глобальной очереди, чтобы он не получил ход в будущем
			TGController->GlobalTurnQueue.Remove(this);

			// Если юнит умер прямо во время своего хода (например, наступил в яд)
			if (TGController->ActiveUnit == this)
			{
				TGController->ActiveUnit = nullptr; // Сбрасываем указатель
				TGController->ProcessNextUnitInQueue(); // Запускаем следующего юнита
			}
		}
	}

	// === 4. АНИМАЦИЯ ИЛИ УДАЛЕНИЕ ===
	if (DeathMontage && UnitMesh)
	{
		UAnimInstance* AnimInstance = UnitMesh->GetAnimInstance();
		if (AnimInstance)
		{
			AnimInstance->Montage_Play(DeathMontage, 1.0f);
		}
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

void ATGUnit::InitializeUnitFromData()
{
    if (!UnitDataTable || UnitID.IsNone()) return;

    static const FString ContextString(TEXT("Unit Data Context"));
    FUnitDataRow* Row = UnitDataTable->FindRow<FUnitDataRow>(UnitID, ContextString, true);

    if (Row)
    {
       // 1. ПРИМЕНЯЕМ ТЕЛО
       if (Row->DefaultMesh && UnitMesh)
       {
          UnitMesh->SetSkeletalMesh(Row->DefaultMesh);
       }

       // 2. ПРИМЕНЯЕМ ГОЛОВУ И ВОЛОСЯНОЙ ПОКРОВ
       if (Row->AppearanceProfiles.Num() > 0 && HeadMesh)
       {
          // Выбираем случайный профиль
          int32 RandomProfileIndex = FMath::RandRange(0, Row->AppearanceProfiles.Num() - 1);
          FAppearanceProfile SelectedProfile = Row->AppearanceProfiles[RandomProfileIndex];

          HeadMesh->SetSkeletalMesh(SelectedProfile.HeadMesh);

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
             int32 HairIdx = FMath::RandRange(0, SelectedProfile.CompatibleHairs.Num());
             ApplyHairAndColor(HairMesh, (HairIdx < SelectedProfile.CompatibleHairs.Num()) ? &SelectedProfile.CompatibleHairs[HairIdx] : nullptr);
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
       Leadership = Row->Leadership;
       MaxHealth = Row->MaxHealth;
       Health = MaxHealth; 
       Initiative = Row->Initiative;
       Speed = Row->Speed;
       CurrentMovementPoints = Speed; 
       AttackRating = Row->AttackRating;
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
       
       if (MainWeaponMesh) MainWeaponMesh->SetStaticMesh(Row->MainWeapon);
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
    }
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
	// Проверяем, совпадает ли текущий угол с целевым (погрешность 2 градуса)
	return FMath::IsNearlyEqual(GetActorRotation().Yaw, TargetRotation.Yaw, 2.0f);
}
void ATGUnit::CompleteAction()
{
	bIsActionInProgress = false; // Снимаем блокировку, ход может идти дальше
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
