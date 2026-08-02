// Fill out your copyright notice in the Description page of Project Settings.
#include "TGPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "DrawDebugHelpers.h"
#include "TGSpell.h"
#include "Components/WidgetComponent.h"

ATGPlayerController::ATGPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATGPlayerController::BeginPlay()
{
	Super::BeginPlay();
	
	bShowMouseCursor = true;
	
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
	
	// Даем 0.2 секунды физике движка на инициализацию перед запуском раунда
	GetWorld()->GetTimerManager().SetTimer(BattleStartTimerHandle, this, &ATGPlayerController::StartNewRound, 0.2f, false);
}

void ATGPlayerController::StartNewRound()
{
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Purple, TEXT("=== ПОЧАТОК НОВОГО РАУНДУ ==="));

	// 1. ПРОВЕРКА НА ДВЕ СЕТКИ И ПОИСК ДОСКИ
	if (!CurrentGrid)
	{
		TArray<AActor*> AllGrids;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGHexGridManager::StaticClass(), AllGrids);
		
		if (AllGrids.Num() > 1 && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Red, TEXT("КРИТИЧНА ПОМИЛКА: На рівні більше однієї сітки! Видаліть зайві копії."));
		}
		if (AllGrids.Num() > 0) CurrentGrid = Cast<ATGHexGridManager>(AllGrids[0]);
	}

	TArray<AActor*> FoundUnits;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGUnit::StaticClass(), FoundUnits);

	GlobalTurnQueue.Empty();
	int32 PlayerCount = 0;
	int32 EnemyCount = 0;

	for (AActor* Actor : FoundUnits)
	{
		ATGUnit* Unit = Cast<ATGUnit>(Actor);
		if (Unit && Unit->Health > 0)
		{
			// === НОВАЯ ИДЕАЛЬНАЯ АВТО-РЕГИСТРАЦИЯ ЧЕРЕЗ ЛУЧ (RAYCAST) ===
			if (Unit->CurrentHexIndex == -1 && CurrentGrid)
			{
				FHitResult Hit;
				// Стреляем лучом от центра юнита вниз на 500 юнитов
				FVector StartLoc = Unit->GetActorLocation() + FVector(0, 0, 50.0f);
				FVector EndLoc = StartLoc - FVector(0, 0, 500.0f);
				
				FCollisionQueryParams Params;
				Params.AddIgnoredActor(Unit); // Игнорируем самого юнита, чтобы луч попал в пол

				if (GetWorld()->LineTraceSingleByChannel(Hit, StartLoc, EndLoc, ECC_Visibility, Params))
				{
					if (UInstancedStaticMeshComponent* ISMC = Cast<UInstancedStaticMeshComponent>(Hit.GetComponent()))
					{
						int32 HitHexIndex = Hit.Item;
						if (HitHexIndex != -1 && HitHexIndex < CurrentGrid->HexGridData.Num())
						{
							Unit->CurrentHexIndex = HitHexIndex;
							CurrentGrid->HexGridData[HitHexIndex].OccupyingUnit = Unit;
						}
					}
				}
				else if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, 10.0f, FColor::Red, FString::Printf(TEXT("ПОМИЛКА: Юніт %s висить у повітрі і не знайшов під собою гекса!"), *Unit->GetName()));
				}
			}
			// ==============================================================

			if (Unit->TeamID == 0) PlayerCount++;
			else if (Unit->TeamID == 1) EnemyCount++;

			Unit->InitiativeRoll = FMath::RandRange(0, 1000);
			Unit->bHasWaited = false; 
			GlobalTurnQueue.Add(Unit);
		}
	}

	if (PlayerCount == 0)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Red, TEXT("ГРА ЗАКІНЧЕНА! Всі ваші юніти загинули."));
		ActiveUnit = nullptr;
		return; 
	}
	if (EnemyCount == 0)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Green, TEXT("ПЕРЕМОГА! Всі вороги знищені."));
		ActiveUnit = nullptr;
		return; 
	}

	if (GlobalTurnQueue.Num() == 0) return;

	GlobalTurnQueue.Sort([](const ATGUnit& A, const ATGUnit& B) {
		if (A.Initiative == B.Initiative) return A.InitiativeRoll > B.InitiativeRoll;
		return A.Initiative > B.Initiative;
	});

	ProcessNextUnitInQueue();
}

void ATGPlayerController::ProcessNextUnitInQueue()
{
	if (CurrentGrid) 
	{
		CurrentGrid->ClearWalkableHexes();
		CurrentGrid->ClearPath();
	}

	if (GlobalTurnQueue.Num() == 0)
	{
		StartNewRound();
		return;
	}

	ActiveUnit = GlobalTurnQueue[0];
	GlobalTurnQueue.RemoveAt(0);

	if (!ActiveUnit || ActiveUnit->Health <= 0)
	{
		ProcessNextUnitInQueue();
		return;
	}

	ActiveUnit->ResetMovementPoints();
	SelectedUnit = ActiveUnit; 

	UpdateInitiativeUI(); 

	if (ActiveUnit->TeamID == 0)
	{
		bIsPlayerTurn = true;
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, TEXT("ВАШ ХІД!"));
       
		if (CurrentGrid && ActiveUnit->CurrentHexIndex != -1) 
		{
			CurrentGrid->ShowWalkableHexes(ActiveUnit->CurrentHexIndex, ActiveUnit->CurrentMovementPoints);
		}
	}
	else
	{
		bIsPlayerTurn = false;
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("ХІД ПРОТИВНИКА!"));
	}
}

void ATGPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
    
	if (ActiveUnit)
	{
		// ИСПРАВЛЕНИЕ: Ждем, если юнит идет ИЛИ если летит стрела / идет анимация атаки!
		if (ActiveUnit->IsMoving() || ActiveUnit->IsActionInProgress())
		{
			// Флаг bWasMoving теперь означает "Юнит был чем-то занят (ходил или атаковал)"
			bWasMoving = true; 
			return; // Прерываем Tick, замораживая игру
		}

		// ЮНИТ ТОЛЬКО ЧТО ЗАКОНЧИЛ ДЕЙСТВИЕ (Стрела попала в цель!)
		if (bWasMoving)
		{
			bWasMoving = false; // Сбрасываем флаг

			if (bIsPlayerTurn)
			{
				if (ActiveUnit->CurrentMovementPoints <= 0)
				{
					if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, TEXT("ОД закончились. Передача ходу!"));
					ProcessNextUnitInQueue(); // Передаем ход ТОЛЬКО когда действие полностью завершилось
					return; 
				}
				else
				{
					if (CurrentGrid) CurrentGrid->ShowWalkableHexes(ActiveUnit->CurrentHexIndex, ActiveUnit->CurrentMovementPoints);
				}
			}
		}

		// Логика ИИ
		if (!bIsPlayerTurn)
		{
			if (ActiveUnit->CurrentMovementPoints > 0)
			{
				ExecuteAITurn(); 
			}
			else
			{
				ProcessNextUnitInQueue(); 
			}
			return; 
		}
	}
    // === 2. ОТРИСОВКА ИНТЕРФЕЙСА ДЛЯ ИГРОКА ===
	if (!bIsPlayerTurn) return;

	// Если мы глубоко в интерфейсе книги — сразу всё выключаем и выходим
	if (CurrentActionState == EPlayerActionState::InUI)
	{
		if (LastHoveredHexIndex != -1)
		{
			LastHoveredHexIndex = -1;
			bShowDamagePreview = false;
			if (HoveredEnemyUnit)
			{
				HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
				HoveredEnemyUnit = nullptr;
			}
			if (CurrentGrid)
			{
				CurrentGrid->HighlightHex(-1);
				CurrentGrid->ClearPath();
			}
		}
		return;
	}

	// Флаг-предохранитель: нашли ли мы валидный гекс под мышкой в ЭТОМ кадре
	bool bFoundValidHex = false; 

	FHitResult HitResult;
	if (GetHitResultUnderCursor(ECC_Visibility, false, HitResult))
	{
		// Проверяем, что мы попали именно по компоненту мешей гексов
		if (UInstancedStaticMeshComponent* ISMC = Cast<UInstancedStaticMeshComponent>(HitResult.GetComponent()))
		{
			int32 HitInstanceIndex = HitResult.Item;
			ATGHexGridManager* HitGrid = Cast<ATGHexGridManager>(HitResult.GetActor());

			// Проверяем, что индекс существует и это действительно рабочая сетка
			if (HitGrid && HitInstanceIndex != -1)
			{
				// Мышка наведена на реальный гекс! Включаем зеленый свет логике
				bFoundValidHex = true; 

				// Срабатывает только при СМЕНЕ гекса
				if (HitInstanceIndex != LastHoveredHexIndex)
				{
					LastHoveredHexIndex = HitInstanceIndex;
					CurrentGrid = HitGrid;
					CurrentGrid->HighlightHex(HitInstanceIndex);

					// --- Логика в зависимости от режима (Бой или Магия) ---
					FHexTileData& HoveredTile = CurrentGrid->HexGridData[HitInstanceIndex];
					ATGUnit* EnemyUnit = HoveredTile.OccupyingUnit;

					// Прячем превью старого врага, если перевели мышку на другую клетку
					if (HoveredEnemyUnit && HoveredEnemyUnit != EnemyUnit)
					{
						HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
						HoveredEnemyUnit = nullptr;
					}

					if (CurrentActionState == EPlayerActionState::CastingSpell)
					{
						// В режиме магии мы не строим синие пути ходьбы
						bShowDamagePreview = false;
					}
					else // Обычный режим (Normal)
					{
						if (ActiveUnit && EnemyUnit && EnemyUnit->TeamID == 1)
						{
							// 1. ДЕБАГ: Мышка точно видит врага! (Если этого синего текста нет - значит мышка бьется о волосы/броню)
							if (GEngine) GEngine->AddOnScreenDebugMessage(10, 2.0f, FColor::Cyan, TEXT("Мышка видит врага!"));

							int32 DistanceToEnemy = CurrentGrid->GetHexDistance(ActiveUnit->CurrentHexIndex, EnemyUnit->CurrentHexIndex);

							// 2. ДЕБАГ: Выводим дистанцию и радиус атаки на экран
							if (GEngine) GEngine->AddOnScreenDebugMessage(11, 2.0f, FColor::Yellow, FString::Printf(TEXT("Дистанция: %d | Радиус Атаки: %d"), DistanceToEnemy, ActiveUnit->AttackRange));

							// 2. ПРОВЕРЯЕМ РАДИУС АТАКИ: Показываем окно только если враг близко!
							if (DistanceToEnemy <= ActiveUnit->AttackRange)
							{
								if (GEngine) GEngine->AddOnScreenDebugMessage(12, 2.0f, FColor::Green, TEXT("ОКНО ДОЛЖНО ПОЯВИТЬСЯ!"));
								
								bShowDamagePreview = true;
								HoveredEnemyUnit = EnemyUnit;

								ActiveUnit->GetPredictedDamageRange(EnemyUnit, PreviewMinDamage, PreviewMaxDamage);
								PreviewMinDeaths = (PreviewMinDamage >= EnemyUnit->Health) ? 1 : 0;
								PreviewMaxDeaths = (PreviewMaxDamage >= EnemyUnit->Health) ? 1 : 0;

								// Враг даст сдачу, если у него есть заряды и мы стоим в радиусе ЕГО атаки
								bPreviewWillRetaliate = (EnemyUnit->CurrentRetaliations > 0 && DistanceToEnemy <= EnemyUnit->AttackRange);
								
								HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(true);
								HoveredEnemyUnit->OnDamagePreviewUpdated(PreviewMinDamage, PreviewMaxDamage, PreviewMinDeaths, PreviewMaxDeaths, bPreviewWillRetaliate);
							}
							else
							{
								// Враг найден, но он СЛИШКОМ ДАЛЕКО — прячем превью
								bShowDamagePreview = false;
								if (HoveredEnemyUnit)
								{
									HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
									HoveredEnemyUnit = nullptr;
								}
							}
						}
						else
						{
							// Навели мышь на пустоту или на своего юнита
							bShowDamagePreview = false;
							if (HoveredEnemyUnit)
							{
								HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
								HoveredEnemyUnit = nullptr;
							}
						}

						// Отрисовка пути перемещения A*
						if (SelectedUnit && CurrentGrid->CurrentReachableHexes.Contains(HitInstanceIndex))
						{
							TArray<int32> Path = CurrentGrid->FindPath(SelectedUnit->CurrentHexIndex, HitInstanceIndex);
							CurrentGrid->DrawPath(Path, SelectedUnit->CurrentHexIndex);
						}
						else if (SelectedUnit)
						{
							CurrentGrid->ClearPath();
						}
					}
				}
			}
		}
	}

	// === ЖЕЛЕЗОБЕТОННАЯ ОЧИСТКА ===
	// Если мышка ушла на UI, в небо или на декорации — затираем за собой всё
	if (!bFoundValidHex)
	{
		if (LastHoveredHexIndex != -1)
		{
			LastHoveredHexIndex = -1;
			bShowDamagePreview = false;

			// Гасим окошко превью урона над врагом
			if (HoveredEnemyUnit)
			{
				HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
				HoveredEnemyUnit = nullptr;
			}

			if (CurrentGrid)
			{
				// Убираем белую рамку фокуса с гекса
				CurrentGrid->HighlightHex(-1); 

				// Очищаем синюю стрелку пути, ТОЛЬКО если мы не целимся магией 
				// (чтобы не стереть фиолетовую сетку заклинаний при движении к кнопкам)
				if (CurrentActionState != EPlayerActionState::CastingSpell)
				{
					CurrentGrid->ClearPath();
				}
			}
		}
	}
	/*
	// === 3. ОБНОВЛЕНИЕ КООРДИНАТ КАЖДЫЙ КАДР ===
	if (bShowDamagePreview && HoveredEnemyUnit)
	{
		FVector ActorOrigin;
		FVector ActorBoxExtent;
		HoveredEnemyUnit->GetActorBounds(true, ActorOrigin, ActorBoxExtent);

		// Поднимаем точку на 50 единиц над макушкой
		FVector WorldTopPoint = ActorOrigin + FVector(0.0f, 0.0f, ActorBoxExtent.Z + 50.0f);

		FVector2D ScreenPosition;
		if (ProjectWorldLocationToScreen(WorldTopPoint, ScreenPosition))
		{
			PreviewScreenPosition = ScreenPosition;
			
			// Дебаг: координаты теперь будут меняться каждую миллисекунду при движении камеры!
			if (GEngine) 
			{
				GEngine->AddOnScreenDebugMessage(2, 0.0f, FColor::Magenta, FString::Printf(TEXT("C++ ScreenPos: X=%f, Y=%f"), ScreenPosition.X, ScreenPosition.Y));
			}
		}
	}*/
}

void ATGPlayerController::HandleHexClick()
{
	if (CurrentActionState == EPlayerActionState::InUI) return;
	if (CurrentActionState == EPlayerActionState::CastingSpell)
	{
		if (CurrentGrid && LastHoveredHexIndex != -1)
		{
			// Проверяем, кликнул ли игрок по подсвеченной цели!
			if (ValidSpellTargets.Contains(LastHoveredHexIndex))
			{
				// Достаем класс заклинания из базы
				if (SpellDatabase.Contains(SelectedSpellName) && SpellDatabase[SelectedSpellName] != nullptr)
				{
					UTGSpell* DefaultSpell = SpellDatabase[SelectedSpellName]->GetDefaultObject<UTGSpell>();
					
					// Здесь ты можешь использовать DefaultSpell->ManaCost, если эта переменная есть в классе!
					// Пока оставим проверку CurrentMana >= 5, как было у тебя
					if (CurrentMana >= DefaultSpell->ManaCost) 
					{
						CurrentMana -= DefaultSpell->ManaCost;
    
						// ВЫЗЫВАЕМ МАГИЮ ИЗ ТВОЕГО C++ КЛАССА!
						DefaultSpell->ExecuteSpell(ActiveUnit, LastHoveredHexIndex, CurrentGrid);
    
						CancelAction(); 

						// Обновляем сетку
						if (ActiveUnit && CurrentGrid)
						{
							CurrentGrid->ClearWalkableHexes();
							CurrentGrid->ShowWalkableHexes(ActiveUnit->CurrentHexIndex, ActiveUnit->CurrentMovementPoints);
						}
					}
					else
					{
						if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Недостатньо мани!"));
					}
				}
			}
			else
			{
				if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Невірна ціль!"));
			}
		}
		return; 
	}
	
	if (!bIsPlayerTurn || !ActiveUnit || ActiveUnit->IsMoving()) return;
	
	if (CurrentGrid && LastHoveredHexIndex != -1 && LastHoveredHexIndex < CurrentGrid->HexGridData.Num())
	{
		FHexTileData& ClickedTile = CurrentGrid->HexGridData[LastHoveredHexIndex];

		if (ClickedTile.OccupyingUnit == nullptr)
		{
			if (CurrentGrid->CurrentReachableHexes.Contains(LastHoveredHexIndex))
			{
				int32 OldIndex = ActiveUnit->CurrentHexIndex;
				TArray<int32> PathToTarget = CurrentGrid->FindPath(OldIndex, LastHoveredHexIndex);

				CurrentGrid->HexGridData[OldIndex].OccupyingUnit = nullptr;
				ClickedTile.OccupyingUnit = ActiveUnit;
				ActiveUnit->CurrentHexIndex = LastHoveredHexIndex;

				TArray<FVector> PathWorldPositions;
				for (int32 PathIndex : PathToTarget)
				{
					FTransform PointTransform;
					CurrentGrid->HexMeshComponent->GetInstanceTransform(PathIndex, PointTransform, false);
					FVector WorldLocation = CurrentGrid->HexMeshComponent->GetComponentTransform().TransformPosition(PointTransform.GetLocation());
					PathWorldPositions.Add(WorldLocation + FVector(0.0f, 0.0f, 20.0f));
				}

				ActiveUnit->StartMoving(PathWorldPositions);
				ActiveUnit->CurrentMovementPoints -= PathToTarget.Num();

				CurrentGrid->ClearWalkableHexes();
				CurrentGrid->ClearPath(); 
			}
		}
		else
		{
			ATGUnit* TargetUnit = ClickedTile.OccupyingUnit;
			if (TargetUnit->TeamID == 1) 
			{
				int32 DistanceToEnemy = CurrentGrid->GetHexDistance(ActiveUnit->CurrentHexIndex, TargetUnit->CurrentHexIndex);

				if (DistanceToEnemy <= ActiveUnit->AttackRange)
				{
					if (ActiveUnit->CurrentMovementPoints >= 1)
					{
						ActiveUnit->CurrentMovementPoints = 0; 
						
						// === НОВОЕ: ПРЯЧЕМ ИНТЕРФЕЙС ПЕРЕД АТАКОЙ ===
						bShowDamagePreview = false;
						
						if (HoveredEnemyUnit)
						{
							HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
							HoveredEnemyUnit = nullptr; // Забываем врага
						}
						
						if (CurrentGrid)
						{
							CurrentGrid->HighlightHex(-1); // Убираем подсветку гекса
							CurrentGrid->ClearPath();      // Убираем стрелочки пути
						}
						// ============================================

						// ПРОСТО ЗАПУСКАЕМ ПРОЦЕСС АТАКИ И БОЛЬШЕ НИЧЕГО НЕ ДЕЛАЕМ!
						ActiveUnit->AttackTarget(TargetUnit, DistanceToEnemy);
					}
				}
				else
				{
					if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Ворог занадто далеко!"));
				}
			}
		}
	}
}

void ATGPlayerController::ExecuteAITurn()
{
	if (!CurrentGrid || !ActiveUnit || ActiveUnit->Health <= 0)
	{
		if (ActiveUnit) ActiveUnit->CurrentMovementPoints = 0;
		return; 
	}

	TArray<AActor*> FoundUnits;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGUnit::StaticClass(), FoundUnits);
	TArray<ATGUnit*> Players;
	
	for (AActor* Actor : FoundUnits)
	{
		ATGUnit* Unit = Cast<ATGUnit>(Actor);
		if (Unit && Unit->TeamID == 0 && Unit->Health > 0) Players.Add(Unit);
	}

	if (Players.Num() == 0)
	{
		ActiveUnit->CurrentMovementPoints = 0;
		return; 
	}

	ATGUnit* ClosestPlayer = nullptr;
	int32 MinDist = 9999;
    
	for (ATGUnit* PlayerUnit : Players)
	{
		int32 Dist = CurrentGrid->GetHexDistance(ActiveUnit->CurrentHexIndex, PlayerUnit->CurrentHexIndex);
		if (Dist < MinDist)
		{
			MinDist = Dist;
			ClosestPlayer = PlayerUnit; 
		}
	}

	if (ClosestPlayer)
	{
		if (MinDist <= ActiveUnit->AttackRange)
		{
			ActiveUnit->CurrentMovementPoints = 0; 
			
			// ИИ ПРОСТО ЗАПУСКАЕТ ПРОЦЕСС АТАКИ
			ActiveUnit->AttackTarget(ClosestPlayer, MinDist);
			
			// Мы удалили отсюда контратаку и мгновенную передачу хода
			return; 
		}
		else
		{
			CurrentGrid->HexGridData[ClosestPlayer->CurrentHexIndex].OccupyingUnit = nullptr;
			TArray<int32> FullPath = CurrentGrid->FindPath(ActiveUnit->CurrentHexIndex, ClosestPlayer->CurrentHexIndex);
			CurrentGrid->HexGridData[ClosestPlayer->CurrentHexIndex].OccupyingUnit = ClosestPlayer;

			if (FullPath.Num() > 0)
			{
				FullPath.RemoveAt(FullPath.Num() - 1); 
				int32 StepsToTake = FMath::Min(FullPath.Num(), ActiveUnit->CurrentMovementPoints);
             
				if (StepsToTake > 0)
				{
					TArray<int32> ActualPath;
					for (int32 i = 0; i < StepsToTake; i++) ActualPath.Add(FullPath[i]);

					CurrentGrid->HexGridData[ActiveUnit->CurrentHexIndex].OccupyingUnit = nullptr;
					int32 NewHexIndex = ActualPath[ActualPath.Num() - 1];
					CurrentGrid->HexGridData[NewHexIndex].OccupyingUnit = ActiveUnit;
					ActiveUnit->CurrentHexIndex = NewHexIndex;

					TArray<FVector> PathWorldPositions;
					for (int32 PathIndex : ActualPath)
					{
						FTransform PointTransform;
						CurrentGrid->HexMeshComponent->GetInstanceTransform(PathIndex, PointTransform, false);
						FVector WorldLocation = CurrentGrid->HexMeshComponent->GetComponentTransform().TransformPosition(PointTransform.GetLocation());
						PathWorldPositions.Add(WorldLocation + FVector(0.0f, 0.0f, 20.0f));
					}

					ActiveUnit->CurrentMovementPoints -= StepsToTake;
					ActiveUnit->StartMoving(PathWorldPositions); 
					return; 
				}
				else
				{
					ActiveUnit->CurrentMovementPoints = 0;
					return;
				}
			}
			else
			{
				ActiveUnit->CurrentMovementPoints = 0;
				return;
			}
		}
	}
	else
	{
		ActiveUnit->CurrentMovementPoints = 0;
		return;
	}
}

void ATGPlayerController::UpdateInitiativeUI()
{
	// 1. Сначала ставим маркер "-1" ВСЕМ живым юнитам на карте
	TArray<AActor*> FoundUnits;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGUnit::StaticClass(), FoundUnits);
	for (AActor* Actor : FoundUnits)
	{
		if (ATGUnit* Unit = Cast<ATGUnit>(Actor))
		{
			if (Unit->Health > 0)
			{
				Unit->OnInitiativeOrderChanged(-1);
			}
		}
	}

	// 2. Текущему (активному) юниту ставим номер 1
	if (ActiveUnit) ActiveUnit->OnInitiativeOrderChanged(1);

	// 3. Остальным в очереди раздаем номера 2, 3, 4...
	for (int32 i = 0; i < GlobalTurnQueue.Num(); i++)
	{
		if (GlobalTurnQueue[i]) GlobalTurnQueue[i]->OnInitiativeOrderChanged(i + 2);
	}
}

void ATGPlayerController::EndTurn()
{
	if (!bIsPlayerTurn || !ActiveUnit) return;
	ActiveUnit->CurrentMovementPoints = 0;
	ProcessNextUnitInQueue();
}

void ATGPlayerController::ActionSkill()
{
	if (!SelectedUnit || !bIsPlayerTurn) return;
	CurrentActionState = EPlayerActionState::CastingSpell;
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Magenta, TEXT("РЕЖИМ ЗАКЛИНАННЯ: Оберіть гекс!"));
}

void ATGPlayerController::ActionDefend()
{
	if (!bIsPlayerTurn || !ActiveUnit) return;

	// ПРОВЕРКА: Есть ли ОД для действия?
	if (ActiveUnit->CurrentMovementPoints < 1)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("Недостатньо ОД для Оборони!"));
		return;
	}

	ActiveUnit->DefenseRating += 5; 
	ActiveUnit->CurrentMovementPoints = 0; // Оборона тратит все ОД
	CurrentActionState = EPlayerActionState::Normal;
    
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Blue, TEXT("Юніт в ОБОРОНІ (+5 Захисту)!"));
	
	// Передаем ход следующему
	ProcessNextUnitInQueue(); 
}

void ATGPlayerController::ActionWait()
{
	if (!bIsPlayerTurn || !ActiveUnit) return;

	// ПРОВЕРКА: Есть ли ОД для действия?
	if (ActiveUnit->CurrentMovementPoints < 1)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("Недостатньо ОД для Очікування!"));
		return;
	}

	if (ActiveUnit->bHasWaited)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("Юніт вже чекав у цьому раунді!"));
		return;
	}

	ActiveUnit->bHasWaited = true;
	GlobalTurnQueue.Add(ActiveUnit); 
    
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Yellow, TEXT("Юніт ЧЕКАЄ (Перенесено в кінець черги)!"));
    
	ActiveUnit = nullptr;
	ProcessNextUnitInQueue();
}

void ATGPlayerController::ActionRetreat()
{
	// Сбежать можно только в свой ход
	if (!bIsPlayerTurn) return;

	// 1. Очищаем глобальную очередь, чтобы никто больше не мог походить
	GlobalTurnQueue.Empty();
	ActiveUnit = nullptr;
	CurrentActionState = EPlayerActionState::Normal;
	
	// 2. Очищаем визуальную сетку (убираем синие гексы и пути)
	if (CurrentGrid) 
	{
		CurrentGrid->ClearWalkableHexes();
		CurrentGrid->ClearPath();
	}
	
	// 3. Выводим сообщение об окончании боя
	if (GEngine) 
	{
		GEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Red, TEXT("ВИ ВТЕКЛИ З ПОЛЯ БОЮ! Бій завершено."));
	}

	// TODO: В будущем здесь будет вызов функции для загрузки глобальной карты 
	// или открытия экрана с итогами боя (Game Over).
}
void ATGPlayerController::StartCastingSpell(FName SpellName)
{
	CurrentActionState = EPlayerActionState::CastingSpell;
	SelectedSpellName = SpellName;

	if (CurrentGrid)
	{
		CurrentGrid->ClearWalkableHexes();
		CurrentGrid->ClearPath();
		ValidSpellTargets.Empty();

		// Ищем заклинание в нашей базе данных
		if (SpellDatabase.Contains(SpellName) && SpellDatabase[SpellName] != nullptr)
		{
			// Получаем класс по умолчанию (чтобы не создавать лишних объектов в памяти)
			UTGSpell* DefaultSpell = SpellDatabase[SpellName]->GetDefaultObject<UTGSpell>();
			if (DefaultSpell)
			{
				// Вызываем твой новый алгоритм из TGSpell.cpp
				ValidSpellTargets = DefaultSpell->GetValidTargets(ActiveUnit, CurrentGrid);
				
				// Рисуем фиолетовые гексы
				CurrentGrid->HighlightSpellTargets(ValidSpellTargets);
			}
		}
		else
		{
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Заклинання не знайдено в базі контролера!"));
		}
	}
}

void ATGPlayerController::CancelAction()
{
	// Если мы были в режиме каста — отменяем его
	if (CurrentActionState == EPlayerActionState::CastingSpell)
	{
		CurrentActionState = EPlayerActionState::Normal;
		SelectedSpellName = NAME_None;
		ValidSpellTargets.Empty();

		if (CurrentGrid)
		{
			CurrentGrid->ClearWalkableHexes(); 
			CurrentGrid->ClearPath();
			CurrentGrid->ClearSpellTargets();
			
			// Возвращаем синюю зону ходьбы текущему юниту!
			if (ActiveUnit && ActiveUnit->CurrentMovementPoints > 0)
			{
				CurrentGrid->ShowWalkableHexes(ActiveUnit->CurrentHexIndex, ActiveUnit->CurrentMovementPoints);
			}
		}
		
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("Чаклунство скасовано!"));
	}
}

void ATGPlayerController::CloseUI()
{
	// Проверяем, есть ли у нас "в рукаве" заклинание (не пустое ли имя)
	// Для типа FName пустая переменная обозначается как NAME_None
	if (SelectedSpellName != NAME_None) 
	{
		// Если заклинание выбрано, возвращаемся в режим прицеливания!
		CurrentActionState = EPlayerActionState::CastingSpell;
	}
	else
	{
		// Если ничего не выбрано, возвращаемся в обычный режим
		CurrentActionState = EPlayerActionState::Normal;
	}
}