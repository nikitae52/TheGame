// Fill out your copyright notice in the Description page of Project Settings.

#pragma once
#include "Engine/DataTable.h"
#include "CoreMinimal.h"
#include "TGEffect.h"
#include "GameFramework/Actor.h"
#include "TGUnit.generated.h"

struct FEffectiveUnitData
{
	int32 AttackRating;
	UStaticMesh* MainWeapon;
	UTexture2D* Portrait;
	TOptional<FTransform> WeaponCorrection;
};

USTRUCT(BlueprintType)
struct FAttachmentData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	UStaticMesh* Mesh;

	// FTransform хранит в себе сразу всё: Location, Rotation и Scale!
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	FTransform RelativeOffset; 

	// Конструктор по умолчанию (чтобы масштаб сразу был 1.0)
	FAttachmentData()
	{
		Mesh = nullptr;
		RelativeOffset = FTransform::Identity;
	}
};
USTRUCT(BlueprintType)
struct FAppearanceProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	USkeletalMesh* HeadMesh;

	// Теперь все элементы волос используют нашу гибкую структуру
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TArray<FAttachmentData> CompatibleHairs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TArray<FAttachmentData> CompatibleBeards;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TArray<FAttachmentData> CompatibleMustaches;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TArray<FAttachmentData> CompatibleEyebrows;
};
// Перелік типів урону для тактичної глибини
USTRUCT(BlueprintType)
struct FUnitDataRow : public FTableRowBase
{
	GENERATED_BODY()

	// --- Визуал и Идентификация ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
	FText UnitName; // Имя для интерфейса (например, "Мечник")

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
	USkeletalMesh* DefaultMesh; // 3D-модель юнита
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
	TArray<FAppearanceProfile> AppearanceProfiles;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
	UTexture2D* UnitPortrait;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals")
        FTransform SkeletalHeadTransform = FTransform(
            FRotator(-90.0f, -25.804044f, 0.0f),            // Твои стандартные углы для лучника
            FVector(-131.507634f, 69.301121f, 0.300000f),   // Твои стандартные координаты для лучника
            FVector(1.0f, 1.0f, 1.0f)                       // Дефолтный масштаб 1.0
        );
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals")
	FVector DefaultMeshScale = FVector(1.0f, 1.0f, 1.0f);
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals")
	FVector MeshWorldOffset = FVector(0.0f, 0.0f, 0.0f);
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad")
	int32 MaxVisualSoldiers = 4; // По умолчанию пусть будет 4

	// --- Ролевые характеристики ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 Leadership = 10;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 MaxHealth = 10;

	// --- Движение ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 Initiative = 10;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 Speed = 5;

	// --- Атака ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 AttackRating = 5;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 MinDamage = 2;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 MaxDamage = 5;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 AttackRange = 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 ArmorPenetration = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	float CritChance = 0.15f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	float CritMultiplier = 1.5f;

	// --- Защита ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 DefenseRating = 5;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	float DodgeChance = 0.05f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 MaxRetaliations = 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	int32 DefaultSquadSize = 4;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	UStaticMesh* MainWeapon; // Меш главного оружия

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Quest Upgrade")
	TArray<FName> UpgradeWeaponQuestIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Quest Upgrade")
	TObjectPtr<UStaticMesh> UpgradedMainWeapon = nullptr;

	/** Mesh-space correction applied before the existing socket transform. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Quest Upgrade")
	FTransform UpgradedWeaponRelativeTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Quest Upgrade", meta = (ClampMin = "0"))
	int32 UpgradedAttackBonus = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Quest Upgrade")
	TObjectPtr<UTexture2D> UpgradedProfilePortrait = nullptr;

	FEffectiveUnitData Resolve(const UWorld* World) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	UStaticMesh* OffhandWeapon; // Меш щита или ничего

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	UStaticMesh* BackpackItem; // Меш колчана или ничего

	// Класс снаряда (Если пусто - юнит бьет в ближнем бою!)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	TSubclassOf<class ATGProjectile> ProjectileClass;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	USkeletalMesh* RangedWeapon; // Специально для луков и арбалетов
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	TSubclassOf<UAnimInstance> RangedWeaponAnimClass;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat Logic")
	TSubclassOf<class UTGCombatAction_Base> MeleeActionClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat Logic")
	TSubclassOf<class UTGCombatAction_Base> RangedActionClass;
	
	// --- Боевая логика ---

	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Class")
	TSubclassOf<class ATGUnit> UnitClass;

	// --- Анимации ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
	UAnimMontage* AttackMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
	UAnimMontage* HitMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
	UAnimMontage* DeathMontage;
};

UENUM(BlueprintType)
enum class EDamageType : uint8
{
	Physical UMETA(DisplayName = "Physical"),
	Fire UMETA(DisplayName = "Fire"),
	Frost UMETA(DisplayName = "Frost"),
	Poison UMETA(DisplayName = "Poison"),
	Arcane UMETA(DisplayName = "Arcane"),
	Pure UMETA(DisplayName = "Pure (Ignores Armor)")
};
USTRUCT(BlueprintType)
struct FActiveBuff
{
	GENERATED_BODY()

	UPROPERTY()
	FName BuffName; // Название (например, "Haste")

	UPROPERTY()
	int32 DurationRounds; // На сколько раундов

	UPROPERTY()
	int32 Value; // Сила эффекта (например, +3 ОД)
};

// Добавь эту структуру перед классом ATGUnit (например, после FActiveBuff):
USTRUCT(BlueprintType)
struct FSquadMemberVisual
{
	GENERATED_BODY()

	UPROPERTY()
	class USceneComponent* MemberRoot = nullptr;

	UPROPERTY()
	class USkeletalMeshComponent* BodyMesh = nullptr;

	UPROPERTY()
	class USkeletalMeshComponent* HeadMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* HairMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* BeardMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* MustacheMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* EyebrowMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* MainWeaponMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* OffhandWeaponMesh = nullptr;

	UPROPERTY()
	class UStaticMeshComponent* BackpackMesh = nullptr;

	UPROPERTY()
	class USkeletalMeshComponent* RangedWeaponMesh = nullptr;
};

UCLASS()
class THEGAME_API ATGUnit : public AActor
{
	GENERATED_BODY()

	
public:	
	// Sets default values for this actor's properties
	ATGUnit();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
protected:
	// Анимации получения урона и смерти
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
	UAnimMontage* HitMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
	UAnimMontage* DeathMontage;

public:
	// Метод, который будет вызывать Anim Notify из анимации
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ApplyCachedDamage();

private:
	// Временный кэш для отложенного нанесения урона
	UPROPERTY()
	ATGUnit* CachedTarget;

	EDamageType CachedDamageType;
	
	UPROPERTY()
	bool bIsPreparingToAttack = false;
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Logic")
	class UTGCombatAction_Base* MeleeCombatAction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Logic")
	class UTGCombatAction_Base* RangedCombatAction;

	UPROPERTY()
	class UTGCombatAction_Base* ActiveCombatAction;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Status")
	bool bIsRooted = false;
	
	
	void PrepareToDefend(ATGUnit* Attacker);

	// Проверка, закончил ли юнит свой поворот
	bool IsFacingTargetRotation() const;
	// --- Универсальные слоты экипировки ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Equipment")
	class UStaticMeshComponent* MainWeaponMesh; // Оружие в ведущей руке (Меч, Посох, Лук)

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Equipment")
	class UStaticMeshComponent* OffhandWeaponMesh; // Левая рука (Щит, Кинжал)

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Equipment")
	class UStaticMeshComponent* BackpackMesh; // На спине (Колчан, Рюкзак, Двуручник)
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	TSubclassOf<class ATGProjectile> ProjectileClass;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
	UAnimMontage* AttackMontage;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animations")
	bool bIsDrawingBow = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Equipment")
	class USkeletalMeshComponent* RangedWeaponMesh;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	class UDataTable* UnitDataTable;

	// Имя строки в таблице (например, "Human_Knight")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	FName UnitID;

	// Функция, которая вытягивает данные из таблицы и применяет к юниту
	UFUNCTION(BlueprintCallable, Category = "Data")
	void InitializeUnitFromData();

	UFUNCTION(BlueprintPure, Category = "Unit|Profile")
	UTexture2D* GetProfilePortrait() const;

	// Applied after table/Blueprint initialization so an explicit count of 1 is preserved.
	UFUNCTION(BlueprintCallable, Category = "Combat|Battle Setup")
	void ApplyBattleInitialState(int32 InitialCount, int32 WoundedHealth, float FacingYaw);

	// Этот метод вызывается каждый раз, когда ты меняешь что-то в редакторе
	virtual void OnConstruction(const FTransform& Transform) override;
	
	// Called every frame
	int32 InitiativeRoll = 0;
	bool bHasWaited = false;
	
	// --- Компонент для Превизуализации Урона ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI")
	class UWidgetComponent* DamagePreviewWidgetComp;

	// Событие для обновления текста в виджете (реализуем в Блюпринте юнита)
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnDamagePreviewUpdated(int32 MinDmg, int32 MaxDmg, int32 MinDeaths, int32 MaxDeaths, bool bWillRetaliate);
	
	void GetPredictedDamageRange(ATGUnit* Target, int32& OutMinDamage, int32& OutMaxDamage);
	
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnInitiativeOrderChanged(int32 QueueNumber);
	
	virtual void Tick(float DeltaTime) override;

	// --- КОМПОНЕНТИ ТА БАЗОВА ЛОГІКА ---
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Components")
	class USkeletalMeshComponent* UnitMesh; // Тело

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Components")
	class USkeletalMeshComponent* HeadMesh; // Голова

	// Компоненты растительности (Static Mesh)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Components")
	class UStaticMeshComponent* HairMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Components")
	class UStaticMeshComponent* BeardMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Components")
	class UStaticMeshComponent* MustacheMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Components")
	class UStaticMeshComponent* EyebrowMesh;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI")
	class UWidgetComponent* HealthWidgetComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Logic")
	int32 CurrentHexIndex = -1;

	// --- РОЛЬОВІ ХАРАКТЕРИСТИКИ (RPG STATS) ---
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Base")
	int32 TeamID = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Base")
	int32 Leadership = 10; // "Вага" юніта або сила його аури

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Health")
	int32 MaxHealth = 10;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Combat|Health")
	int32 Health = 10;

	// --- РУХ ТА ІНІЦІАТИВА ---
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Movement")
	int32 Initiative = 10; // Хто ходить першим (для черги ініціативи)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Movement")
	int32 Speed = 5; // Дальність ходу (Замінило MaxMovementPoints)
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Movement")
	int32 CurrentMovementPoints = 5;

	// --- АТАКА ТА УРОН ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	int32 AttackRating = 5; // Сила удару (пробиває захист)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	int32 MinDamage = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	int32 MaxDamage = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	int32 AttackRange = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	int32 ArmorPenetration = 0; // Ігнорує X одиниць броні цілі

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	float CritChance = 0.15f; // 15% шансу на критичний удар

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Offense")
	float CritMultiplier = 1.5f; // Урон х1.5 при криті

	// --- ЗАХИСТ ТА ВИЖИВАННЯ ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Defense")
	int32 DefenseRating = 5; // Зменшує отримуваний урон
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Defense")
	int32 BaseDefenseRating = 5; // Зменшує отримуваний урон

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Defense")
	float DodgeChance = 0.05f; // 5% шансу ухилитися від фізичної атаки

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Defense")
	TMap<EDamageType, float> DamageResistances; // Резисти у відсотках (наприклад, Fire: 0.5 = 50% зменшення урону)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Defense")
	int32 MaxRetaliations = 1; // Скільки разів за раунд може дати здачі

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Defense")
	int32 CurrentRetaliations = 1;

	// --- БОЙОВІ ТА ЛОГІЧНІ ФУНКЦІЇ ---
	
	// Відновлення очок на початку ходу
	void ResetMovementPoints();
	
	// Функція для запуску фізичного руху модельки
	void StartMoving(const TArray<FVector>& PathPoints);
	
	// НОВА ФУНКЦІЯ: Нанесення урону цілі з розрахунком усієї математики
	// Добавили параметр DistanceToTarget
	bool AttackTarget(ATGUnit* Target, int32 DistanceToTarget, EDamageType DamageType = EDamageType::Physical,
		bool bIsRetaliation = false);
	bool IsCombatAlive() const { return Health > 0 && UnitCount > 0; }
	bool UsesMeleeAttack(int32 DistanceToTarget) const;
	bool CanRetaliate(int32 DistanceToAttacker) const;

	// Оновлена функція отримання урону (тепер приймає тип урону)
	bool ReceiveDamage(int32 FinalDamage, EDamageType DamageType, ATGUnit* Attacker);
	
	void PlayDeath();
	
	// Магическая функция! Мы вызываем её в C++, а реализуем визуально в Блюпринте
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnHealthChanged(float HealthPercentage, FLinearColor HealthColor);
	
	// Статус руху (для контролера)
	bool IsMoving() const { return bIsMoving; }
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Effects")
	TArray<UTGEffect*> ActiveEffects;
    
	// Функция наложения баффа
	UFUNCTION(BlueprintCallable, Category = "Effects")
	void ApplyEffect(TSubclassOf<UTGEffect> EffectClass);
	
	// Проверка, идет ли сейчас атака или полет стрелы
	bool IsActionInProgress() const { return bIsActionInProgress || bIsPreparingToAttack; }

	// Эту функцию будет вызывать стрела при попадании (или сам юнит при мили-атаке)
	void CompleteAction();
	void CompleteMeleeAttack(ATGUnit* Target);
	void CheckSurfaceEffect();
	
	
	// === ПАРАМЕТРЫ ОТРЯДА (SQUAD SYSTEM) ===
	
	// Максимальное (стартовое) количество солдат в отряде
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Squad", meta = (ClampMin = "1"))
	int32 MaxUnitCount = 4;

	// Текущее количество живых солдат в отряде
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Combat|Squad")
	int32 UnitCount = 4;

	// Сколько максимум 3D-фигурок может одновременно стоять на одном гексе (от 1 до 5)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Squad", meta = (ClampMin = "1", ClampMax = "5"))
	int32 MaxVisualSoldiers = 4;

	// Масштаб фигурок, когда их на гексе больше одной (чтобы помещались в гекс)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Squad")
	float SquadMemberScale = 0.65f;

	// Радиус разброса строя внутри гекса
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Squad")
	float FormationRadius = 35.0f;

	// Дополнительные визуальные солдаты на гексе (помимо главного UnitMesh)
	UPROPERTY()
	TArray<FSquadMemberVisual> ExtraSquadVisuals;

	// Вычисляет общее здоровье всего отряда
	UFUNCTION(BlueprintPure, Category = "Combat|Squad")
	int32 GetTotalSquadHealth() const;

	// Вычисляет, сколько солдат погибнет от указанного урона (для превью и боя)
	UFUNCTION(BlueprintPure, Category = "Combat|Squad")
	int32 CalculatePredictedDeaths(int32 IncomingDamage) const;

	// Сколько 3D-фигурок должно отображаться на гексе прямо сейчас
	int32 GetTargetVisualSoldierCount() const;

	// Перестраивает фигурки на гексе в зависимости от текущего UnitCount
	UFUNCTION(BlueprintCallable, Category = "Combat|Squad")
	void UpdateSquadVisuals();
	void UpdateSquadCasualties(ATGUnit* Attacker = nullptr);

	// Возвращает локальное смещение для i-го бойца при общем числе TotalVisible
	FVector GetFormationOffset(int32 SoldierIndex, int32 TotalVisible) const;

	// Проигрывает анимацию (монтаж) сразу на всех живых бойцах отряда
	void PlayMontageOnSquad(class UAnimMontage* MontageToPlay);

	// Событие для UI: вызывается при изменении численности отряда (чтобы обновлять цифру в виджете)
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnUnitCountChanged(int32 NewUnitCount);
	
	UFUNCTION(BlueprintCallable, Category = "Squad | Combat")
	TArray<FVector> GetSquadMuzzleLocations(FName SocketName = TEXT("MainWeapon_Socket")) const;
	
	USkeletalMeshComponent* GetRandomSquadBodyMesh() const;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals")
	FVector MeshWorldOffset = FVector(0.0f, 0.0f, 0.0f);

private:
	void EquipMainWeapon(const FEffectiveUnitData& Data);
	TOptional<FTransform> MainWeaponTransformBeforeUpgrade;

	// Массив координат (в мире), по которым пойдет юнит
	TArray<FVector> CurrentPath;
	int32 CurrentPointIndex = 0;
	bool bIsMoving = false;

	// Скорость физического движения (можешь менять)
	UPROPERTY(EditAnywhere, Category = "Stats")
	float MoveSpeed = 600.0f;

	// === НОВЫЕ ПЕРЕМЕННЫЕ ДЛЯ ПОВОРОТА ===
	// Направление, куда юнит ДОЛЖЕН смотреть в данный момент
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Rotation", meta = (AllowPrivateAccess = "true"))
	FRotator TargetRotation;

	// Скорость плавного вращения (чем больше значение, тем быстрее поворот)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Rotation", meta = (AllowPrivateAccess = "true"))
	float RotationSpeed = 10.0f;
	UPROPERTY()
	bool bIsActionInProgress = false;
	bool bRetaliationAttack = false;
	bool bAttackDamageDispatched = false;
	bool bAwaitingAttackMontage = false;
	bool bAttackActionComplete = false;
	bool IsAttackMontageActive() const;
};
