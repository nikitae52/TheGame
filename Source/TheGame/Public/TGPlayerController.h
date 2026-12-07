// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TGPlayerController.generated.h"

// Перелік режимів, у яких може перебувати гравець
UENUM(BlueprintType)
enum class EPlayerActionState : uint8
{
    Normal UMETA(DisplayName = "Normal (Move & Attack)"),
    CastingSpell UMETA(DisplayName = "Casting Spell"),
    InUI UMETA(DisplayName = "In UI (Spellbook/Menu)") // <-- НОВИЙ СТЕЙТ
};

UCLASS()
class THEGAME_API ATGPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    ATGPlayerController();
    
    virtual void Tick(float DeltaTime) override;
    bool InputKey(const FInputKeyEventArgs& Params) override;
    void FlushPressedKeys() override;
    void CancelBattleCameraInput();
    
    // Добавь это в секцию UPROPERTY, где у тебя лежат другие переменные контроллера
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spells")
    TMap<FName, TSubclassOf<class UTGSpell>> SpellDatabase;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Setup")
    TSubclassOf<class ATGUnit> UnitBlueprintClass;
    
    UFUNCTION(BlueprintCallable, Category = "Input")
    void HandleHexClick();
    
protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Battle Camera")
    TObjectPtr<class UTGBattleCameraComponent> BattleCamera;

    int32 LastHoveredHexIndex = -1;
    class ATGHexGridManager* CurrentGrid = nullptr;

    // === БЕЗОПАСНЫЙ СТАРТ ===
    bool bBattleStarted = false;
    int32 FrameDelayCounter = 0;
    bool bWasMoving = false;
    TWeakObjectPtr<class ATGUnit> Retaliator;
    bool bRetaliationStarted = false;
    bool ProcessRetaliation();
    bool IsTurnActionPending() const;
    bool FinishBattleIfDecided();

public:
    
    UPROPERTY(BlueprintReadWrite, Category = "Combat")
    int32 CurrentRound = 0;

    // Пустое событие, которое мы реализуем в Блюпринте
    UFUNCTION(BlueprintImplementableEvent, Category = "UI")
    void PlayRoundNotification(int32 RoundNum);
    // Список гексов, на которые можно скастовать выбранное заклинание
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
    TArray<int32> ValidSpellTargets;
    
    UFUNCTION(BlueprintCallable, Category = "UI")
    void CloseUI();

    // Функция старта колдовства (вызовем из карточки заклинания)
    UFUNCTION(BlueprintCallable, Category = "Magic")
    void StartCastingSpell(FName SpellName);

    // Универсальная отмена (нажмем на ПКМ или другие кнопки)
    UFUNCTION(BlueprintCallable, Category = "Magic")
    void CancelAction();
    // Глобальная очередь всех живых юнитов на поле
    UPROPERTY()
    TArray<class ATGUnit*> GlobalTurnQueue;

    // Юнит, который ходит прямо сейчас
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game State")
    class ATGUnit* ActiveUnit = nullptr;

    // Функции логики очереди
    void StartNewRound();
    void ProcessNextUnitInQueue();
    void UpdateInitiativeUI();
    void ExecuteAITurn();
    void QueueRetaliation(ATGUnit* Attacker, ATGUnit* Defender);
    void OnUnitDefeated(ATGUnit* Unit);
    
    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Magic")
    FName SelectedSpellName;

    // UI и текущий юнит для интерфейса
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game State")
    class ATGUnit* SelectedUnit = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game State")
    bool bIsPlayerTurn = true;

    // -- МАНА ГЕРОЯ --
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hero Stats")
    int32 MaxMana = 100;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hero Stats")
    int32 CurrentMana = 1;

    // -- ПОТОЧНИЙ СТАН --
    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Game State")
    EPlayerActionState CurrentActionState = EPlayerActionState::Normal;

    // -- ФУНКЦІЇ КНОПОК ДІЙ --
    UFUNCTION(BlueprintCallable, Category = "Turn System")
    void EndTurn();

    UFUNCTION(BlueprintCallable, Category = "Actions")
    void ActionSkill();

    UFUNCTION(BlueprintCallable, Category = "Actions")
    void ActionDefend();

    UFUNCTION(BlueprintCallable, Category = "Actions")
    void ActionWait();

    UFUNCTION(BlueprintCallable, Category = "Actions")
    void ActionRetreat();
    
    FTimerHandle BattleStartTimerHandle;
    
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    bool bShowDamagePreview = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    int32 PreviewMinDamage = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    int32 PreviewMaxDamage = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    bool bPreviewWillRetaliate = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    int32 PreviewMinDeaths = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    int32 PreviewMaxDeaths = 0;
    
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    FVector2D PreviewScreenPosition;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Preview")
    class ATGUnit* HoveredEnemyUnit = nullptr;
    
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars")
    float UIReferenceCameraDistance = 1800.0f; // Эталонная дистанция камеры

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars")
    float UIMinCameraScale = 0.50f; // Минимальный размер при сильном отдалении камеры

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars")
    float UIMaxCameraScale = 0.85f; // Максимальный размер при приближении камеры

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars")
    float UIFocusedScaleMultiplier = 1.25f; // Множитель увеличения активного/наведенного отряда

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars")
    float UIUnfocusedScaleMultiplier = 1.0f; // Множитель размера обычных отрядов

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars")
    FVector2D UIMinSeparation = FVector2D(135.0f, 60.0f); // Дистанция расталкивания (X - ширина, Y - высота)
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float UIFocusedOpacity = 1.0f; // Прозрачность активного или наведенного отряда

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI | Squad HealthBars", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float UIUnfocusedOpacity = 0.85f; // Прозрачность всех остальных (ненаведенных) отрядов
};
