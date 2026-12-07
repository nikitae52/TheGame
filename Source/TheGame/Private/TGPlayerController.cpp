// Fill out your copyright notice in the Description page of Project Settings.
#include "TGPlayerController.h"
#include "TGBattleCameraComponent.h"
#include "Battle/TGBattleWorldSubsystem.h"
#include "JRPGPrototype.h"
#include "Kismet/GameplayStatics.h"
#include "TGUnit.h"
#include "TGHexGridManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "DrawDebugHelpers.h"
#include "TGSpell.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"

ATGPlayerController::ATGPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	BattleCamera = CreateDefaultSubobject<UTGBattleCameraComponent>(TEXT("BattleCamera"));
}

bool ATGPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	return (IsLocalController() && BattleCamera->HandleInput(*this, Params)) || Super::InputKey(Params);
}

void ATGPlayerController::FlushPressedKeys()
{
	CancelBattleCameraInput();
	Super::FlushPressedKeys();
}

void ATGPlayerController::CancelBattleCameraInput()
{
	if (BattleCamera) BattleCamera->ClearInput(*this);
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
	const auto* BattleSetup = GetWorld()->GetSubsystem<UTGBattleWorldSubsystem>();
	if (!BattleSetup || !BattleSetup->IsManagedBattle())
		GetWorld()->GetTimerManager().SetTimer(BattleStartTimerHandle, this, &ATGPlayerController::StartNewRound, 0.2f, false);
}

void ATGPlayerController::StartNewRound()
{
	if (const auto* BattleSetup = GetWorld()->GetSubsystem<UTGBattleWorldSubsystem>(); BattleSetup && BattleSetup->IsManagedBattle() && !BattleSetup->IsBattleReady()) return;
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Purple, NSLOCTEXT("CombatFeedback", "RoundStart", "=== ПОЧАТОК НОВОГО РАУНДУ ===").ToString());
	
	CurrentRound++;
	PlayRoundNotification(CurrentRound);
	
	// 1. ПРОВЕРКА НА ДВЕ СЕТКИ И ПОИСК ДОСКИ
	if (!CurrentGrid)
	{
		TArray<AActor*> AllGrids;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGHexGridManager::StaticClass(), AllGrids);
		
		if (AllGrids.Num() > 1 && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "DuplicateGrids", "КРИТИЧНА ПОМИЛКА: На рівні більше однієї сітки! Видаліть зайві копії.").ToString());
		}
		if (AllGrids.Num() > 0) CurrentGrid = Cast<ATGHexGridManager>(AllGrids[0]);
	}
	
	if (CurrentGrid) 
	{
		CurrentGrid->UpdateSurfaces();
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
					GEngine->AddOnScreenDebugMessage(-1, 10.0f, FColor::Red, FText::Format(NSLOCTEXT("CombatFeedback", "UnitNotOnGrid", "ПОМИЛКА: Юніт {0} висить у повітрі і не знайшов під собою гекса!"), FText::AsCultureInvariant(Unit->GetName())).ToString());
				}
			}
			// ==============================================================

			if (Unit->TeamID == 0) PlayerCount++;
			else if (Unit->TeamID == 1) EnemyCount++;

			Unit->InitiativeRoll = FMath::RandRange(0, 1000);
			Unit->CurrentRetaliations = Unit->MaxRetaliations;
			Unit->bHasWaited = false; 
			GlobalTurnQueue.Add(Unit);
		}
	}

	if (PlayerCount == 0)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "Defeat", "ГРА ЗАКІНЧЕНА! Всі ваші юніти загинули.").ToString());
		ActiveUnit = nullptr;
		return; 
	}
	if (EnemyCount == 0)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Green, NSLOCTEXT("CombatFeedback", "Victory", "ПЕРЕМОГА! Всі вороги знищені.").ToString());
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
	// Сброс флага движения для нового юнита
	bWasMoving = false; 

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

	// Юнит восстанавливает ОД и получает периодический урон от яда/огня
	ActiveUnit->ResetMovementPoints();

	// === НОВАЯ ЗАЩИТА: ПРОВЕРКА НА СМЕРТЬ ОТ ЯДА В НАЧАЛЕ ХОДА ===
	// Если юнит умер от эффектов, PlayDeath уже передал ход дальше, прерываем эту функцию
	if (!ActiveUnit || ActiveUnit->Health <= 0)
	{
		return; 
	}

	SelectedUnit = ActiveUnit; 

	UpdateInitiativeUI(); 

	if (ActiveUnit->TeamID == 0)
	{
		bIsPlayerTurn = true;
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, NSLOCTEXT("CombatFeedback", "PlayerTurn", "ВАШ ХІД!").ToString());
       
		if (CurrentGrid && ActiveUnit->CurrentHexIndex != -1) 
		{
			CurrentGrid->ShowWalkableHexes(ActiveUnit->CurrentHexIndex, ActiveUnit->CurrentMovementPoints);
		}
	}
	else
	{
		bIsPlayerTurn = false;
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "EnemyTurn", "ХІД ПРОТИВНИКА!").ToString());
	}
}

void ATGPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (const auto* BattleSetup = GetWorld()->GetSubsystem<UTGBattleWorldSubsystem>(); BattleSetup && BattleSetup->IsManagedBattle() && !BattleSetup->IsBattleReady()) return;
	BattleCamera->UpdateView(*this, CurrentGrid, DeltaTime);
    
	{
		TArray<AActor*> AllUnitActors;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGUnit::StaticClass(), AllUnitActors);

		struct FUnitUIData
		{
			ATGUnit* Unit;
			UUserWidget* Widget;
			FVector2D BaseScreenPos;
			FVector2D PushOffset;
			float TargetScale;
			bool bIsFocused;
		};

		TArray<FUnitUIData> UIDataList;
		FVector CamLoc = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;

		// 1. Собираем экранные координаты всех живых отрядов
		for (AActor* Actor : AllUnitActors)
		{
			ATGUnit* Unit = Cast<ATGUnit>(Actor);
			if (!Unit || Unit->Health <= 0 || !Unit->HealthWidgetComp) continue;

			UUserWidget* Widget = Unit->HealthWidgetComp->GetUserWidgetObject();
			if (!Widget) continue;

			FVector2D ScreenPos;
			if (ProjectWorldLocationToScreen(Unit->HealthWidgetComp->GetComponentLocation(), ScreenPos))
			{
				// Базовый масштаб от дистанции камеры
				float DistToCam = FVector::Dist(Unit->GetActorLocation(), CamLoc);
				float CamScale = FMath::Clamp(UIReferenceCameraDistance / FMath::Max(1.0f, DistToCam), UIMinCameraScale, UIMaxCameraScale);

				const bool bHoverFocus = bIsPlayerTurn &&
				((Unit == HoveredEnemyUnit) ||
				(Unit->CurrentHexIndex != -1 && Unit->CurrentHexIndex == LastHoveredHexIndex));

				bool bFocused = (Unit == ActiveUnit) || bHoverFocus;

				float FinalScale = bFocused ? (CamScale * UIFocusedScaleMultiplier) : (CamScale * UIUnfocusedScaleMultiplier);

				UIDataList.Add({ Unit, Widget, ScreenPos, FVector2D::ZeroVector, FinalScale, bFocused });
			}
		}

		// 2. Алгоритм магнитного расталкивания (проверяем пары виджетов на пересечение)
		const float MinSepX = UIMinSeparation.X; // Минимальная дистанция между плашками по горизонтали (в пикселях)
		const float MinSepY = UIMinSeparation.Y; // Минимальная дистанция между плашками по вертикали (в пикселях)

		for (int32 Iter = 0; Iter < 2; ++Iter)
		{
			for (int32 i = 0; i < UIDataList.Num(); ++i)
			{
				for (int32 j = i + 1; j < UIDataList.Num(); ++j)
				{
					FVector2D PosA = UIDataList[i].BaseScreenPos + UIDataList[i].PushOffset;
					FVector2D PosB = UIDataList[j].BaseScreenPos + UIDataList[j].PushOffset;

					FVector2D Diff = PosA - PosB;
					float OverlapX = MinSepX - FMath::Abs(Diff.X);
					float OverlapY = MinSepY - FMath::Abs(Diff.Y);

					if (OverlapX > 0.0f && OverlapY > 0.0f)
					{
						if (OverlapY < OverlapX)
						{
							float SignY = (Diff.Y >= 0.0f) ? 1.0f : -1.0f;
							UIDataList[i].PushOffset.Y += SignY * (OverlapY * 0.5f);
							UIDataList[j].PushOffset.Y -= SignY * (OverlapY * 0.5f);
						}
						else
						{
							float SignX = (Diff.X >= 0.0f) ? 1.0f : -1.0f;
							UIDataList[i].PushOffset.X += SignX * (OverlapX * 0.5f);
							UIDataList[j].PushOffset.X -= SignX * (OverlapX * 0.5f);
						}
					}
				}
			}
		}

		// 3. Плавно применяем смещение, масштаб и прозрачность к каждому виджету
		for (FUnitUIData& Data : UIDataList)
		{
			FVector2D CurrentTrans = Data.Widget->GetRenderTransform().Translation;
			FVector2D NewTrans = FMath::Vector2DInterpTo(CurrentTrans, Data.PushOffset, DeltaTime, 12.0f);
			Data.Widget->SetRenderTranslation(NewTrans);

			FVector2D CurrentScale = Data.Widget->GetRenderTransform().Scale;
			FVector2D NewScale = FMath::Vector2DInterpTo(CurrentScale, FVector2D(Data.TargetScale, Data.TargetScale), DeltaTime, 10.0f);
			Data.Widget->SetRenderScale(NewScale);

			float TargetOpacity = Data.bIsFocused ? UIFocusedOpacity : UIUnfocusedOpacity;
			float CurrentOpacity = Data.Widget->GetRenderOpacity();
			Data.Widget->SetRenderOpacity(FMath::FInterpTo(CurrentOpacity, TargetOpacity, DeltaTime, 10.0f));
		}
	}
	
	if (ProcessRetaliation()) return;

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
					if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, NSLOCTEXT("CombatFeedback", "NoActionsLeft", "Очки дій вичерпано. Хід переходить далі!").ToString());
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
	if (CurrentActionState == EPlayerActionState::InUI || BattleCamera->IsDragging())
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
					
					// УДАЛЕНО: CurrentGrid->HighlightHex(HitInstanceIndex); (Мы больше не светим всё подряд)

					bool bAllowHoverDecal = false; // НОВЫЙ ФЛАГ: Разрешено ли подсвечивать гекс?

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
						bShowDamagePreview = false;
						
						// В режиме магии разрешаем ховер только если гекс есть в списке целей заклинания
						if (ValidSpellTargets.Contains(HitInstanceIndex))
						{
							bAllowHoverDecal = true;
						}
					}
					else // Обычный режим (Normal)
					{
						// 1. ПРОВЕРКА: Если мышка на гексе, где стоит АКТИВНЫЙ юнит — глушим подсветку
						if (ActiveUnit && HitInstanceIndex == ActiveUnit->CurrentHexIndex)
						{
							bAllowHoverDecal = false;
						}
						// 2. ПРОВЕРКА: Если гекс пустой и мы можем на него пойти — разрешаем подсветку
						else if (HoveredTile.OccupyingUnit == nullptr && CurrentGrid->CurrentReachableHexes.Contains(HitInstanceIndex))
						{
							bAllowHoverDecal = true;
						}

						// 3. ПРОВЕРКА: Атака врага
						// 3. ПРОВЕРКА: Атака врага
						if (ActiveUnit && EnemyUnit && EnemyUnit->TeamID == 1)
						{
							int32 DistanceToEnemy = CurrentGrid->GetHexDistance(ActiveUnit->CurrentHexIndex, EnemyUnit->CurrentHexIndex);

							// === НОВОЕ: ПРОВЕРКА ДЫМОВОЙ ЗАВЕСЫ ===
							// Если наш юнит стрелок (Range > 1) и враг далеко (Distance > 1) 
							// И враг стоит в Токсичном Облаке -> мы его не видим!
							bool bTargetHidden = false;

							// Атакуем только если враг в радиусе И не спрятан в дыму
							if (ActiveUnit->AttackRange > 1 && DistanceToEnemy > 1)
                      {
                         FVector StartLoc = CurrentGrid->HexGridData[ActiveUnit->CurrentHexIndex].WorldLocation;
                         FVector EndLoc = HoveredTile.WorldLocation; // Куда целимся
                         
                         // Проверяем все гексы на карте
                         for (const FHexTileData& Tile : CurrentGrid->HexGridData)
                         {
                            // Если на гексе есть ядовитое облако
                            if (Tile.SurfaceType == EHexSurfaceType::ToxicCloud)
                            {
                               // Находим ближайшую точку на линии выстрела к центру этого облака
                               FVector ClosestPoint = FMath::ClosestPointOnSegment(Tile.WorldLocation, StartLoc, EndLoc);
                               
                               // Если дистанция от центра облака до линии выстрела меньше радиуса гекса — линия проходит сквозь дым!
                               if (FVector::Dist(Tile.WorldLocation, ClosestPoint) < CurrentGrid->HexSize * 0.75f)
                               {
                                  bTargetHidden = true;
                                  break; // Дальше проверять нет смысла, ничего не видим
                               }
                            }
                         }
                      }

                      // Атакуем только если враг в радиусе И не спрятан за дымом/в дыму
                      if (DistanceToEnemy <= ActiveUnit->AttackRange && !bTargetHidden)
                      {
                         bAllowHoverDecal = true; // Разрешаем ховер, так как враг в зоне атаки!
                         
                         bShowDamagePreview = true;
                         HoveredEnemyUnit = EnemyUnit;

                         ActiveUnit->GetPredictedDamageRange(EnemyUnit, PreviewMinDamage, PreviewMaxDamage);
                      	PreviewMinDeaths = EnemyUnit->CalculatePredictedDeaths(PreviewMinDamage);
                      	PreviewMaxDeaths = EnemyUnit->CalculatePredictedDeaths(PreviewMaxDamage);

                         bPreviewWillRetaliate = ActiveUnit->UsesMeleeAttack(DistanceToEnemy)
                             && EnemyUnit->CanRetaliate(DistanceToEnemy);
                         
                         HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(true);
                         HoveredEnemyUnit->OnDamagePreviewUpdated(PreviewMinDamage, PreviewMaxDamage, PreviewMinDeaths, PreviewMaxDeaths, bPreviewWillRetaliate);
                      }
							else
							{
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
							bShowDamagePreview = false;
							if (HoveredEnemyUnit)
							{
								HoveredEnemyUnit->DamagePreviewWidgetComp->SetVisibility(false);
								HoveredEnemyUnit = nullptr;
							}
						}

						// Отрисовка пути перемещения A* (Рисуем путь только если гекс пустой)
						if (SelectedUnit && CurrentGrid->CurrentReachableHexes.Contains(HitInstanceIndex) && HoveredTile.OccupyingUnit == nullptr)
						{
							TArray<int32> Path = CurrentGrid->FindPath(SelectedUnit->CurrentHexIndex, HitInstanceIndex);
							CurrentGrid->DrawPath(Path, SelectedUnit->CurrentHexIndex);
						}
						else if (SelectedUnit)
						{
							CurrentGrid->ClearPath();
						}
					}

					// ФИНАЛ: Включаем или выключаем рамку на основе нашего умного флага
					if (bAllowHoverDecal)
					{
						CurrentGrid->HighlightHex(HitInstanceIndex);
					}
					else
					{
						CurrentGrid->HighlightHex(-1); // Гасим курсор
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
				GEngine->AddOnScreenDebugMessage(2, 0.0f, FColor::Magenta, FText::Format(NSLOCTEXT("CombatFeedback", "ScreenPosition", "Позиція на екрані: X={0}, Y={1}"), ScreenPosition.X, ScreenPosition.Y).ToString());
			}
		}
	}*/
}

void ATGPlayerController::HandleHexClick()
{
	if (CurrentActionState == EPlayerActionState::InUI || BattleCamera->IsDragging() || IsTurnActionPending()) return;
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
						if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "NotEnoughMana", "Недостатньо мани!").ToString());
					}
				}
			}
			else
			{
				if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "InvalidTarget", "Недійсна ціль!").ToString());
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
			if (ActiveUnit->bIsRooted)
			{
				if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, NSLOCTEXT("CombatFeedback", "FrozenUnit", "Боєць примерз до льоду й не може рухатися!").ToString());
				return; // Прерываем движение!
			}
			
			if (CurrentGrid->CurrentReachableHexes.Contains(LastHoveredHexIndex))
			{
				const int32 OldIndex = ActiveUnit->CurrentHexIndex;
				const TArray<int32> PathToTarget = CurrentGrid->FindPath(OldIndex, LastHoveredHexIndex);
				if (PathToTarget.IsEmpty() || PathToTarget.Last() != LastHoveredHexIndex) return;

				TArray<FVector> PathWorldPositions;
				int32 TotalMoveCost = 0;
				for (int32 PathIndex : PathToTarget)
				{
					const int32 Cost = CurrentGrid->GetTileMoveCost(PathIndex);
					FTransform PointTransform;
					if (Cost == 0 || Cost > ActiveUnit->CurrentMovementPoints - TotalMoveCost
						|| !CurrentGrid->HexMeshComponent->GetInstanceTransform(PathIndex, PointTransform, false)) return;
					TotalMoveCost += Cost;
					FVector WorldLocation = CurrentGrid->HexMeshComponent->GetComponentTransform().TransformPosition(PointTransform.GetLocation());
					PathWorldPositions.Add(WorldLocation + FVector(0.0f, 0.0f, 20.0f));
				}

				CurrentGrid->HexGridData[OldIndex].OccupyingUnit = nullptr;
				ClickedTile.OccupyingUnit = ActiveUnit;
				ActiveUnit->CurrentHexIndex = LastHoveredHexIndex;
				ActiveUnit->CurrentMovementPoints -= TotalMoveCost;
				ActiveUnit->StartMoving(PathWorldPositions);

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
					// === ПРОВЕРКА ДЫМОВОЙ ЗАВЕСЫ ПРИ КЛИКЕ (Line of Sight) ===
					bool bTargetHidden = false;
					if (ActiveUnit->AttackRange > 1 && DistanceToEnemy > 1)
					{
						FVector StartLoc = CurrentGrid->HexGridData[ActiveUnit->CurrentHexIndex].WorldLocation;
						FVector EndLoc = ClickedTile.WorldLocation; // Куда кликаем
						
						for (const FHexTileData& Tile : CurrentGrid->HexGridData)
						{
							if (Tile.SurfaceType == EHexSurfaceType::ToxicCloud)
							{
								FVector ClosestPoint = FMath::ClosestPointOnSegment(Tile.WorldLocation, StartLoc, EndLoc);
								if (FVector::Dist(Tile.WorldLocation, ClosestPoint) < CurrentGrid->HexSize * 0.75f)
								{
									bTargetHidden = true;
									break;
								}
							}
						}
					}

					if (bTargetHidden)
					{
						if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "TargetHidden", "Ціль прихована за хмарою отрути. Лучники її не бачать.").ToString());
					}
					else if (ActiveUnit->CurrentMovementPoints >= 1)
					{
						if (!ActiveUnit->AttackTarget(TargetUnit, DistanceToEnemy)) return;
						ActiveUnit->CurrentMovementPoints = 0;
						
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
				}
				else
				{
					if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "EnemyOutOfRange", "Ворог занадто далеко!").ToString());
				}
			}
		}
	}
}

bool ATGPlayerController::IsTurnActionPending() const
{
	return bRetaliationStarted || Retaliator.IsValid()
		|| (IsValid(ActiveUnit) && (ActiveUnit->IsMoving() || ActiveUnit->IsActionInProgress()));
}

void ATGPlayerController::QueueRetaliation(ATGUnit* Attacker, ATGUnit* Defender)
{
	if (Attacker != ActiveUnit || !IsValid(Attacker) || !Attacker->IsCombatAlive()
		|| !IsValid(Defender) || Defender->TeamID == Attacker->TeamID || !CurrentGrid || bRetaliationStarted
		|| !CurrentGrid->HexGridData.IsValidIndex(Attacker->CurrentHexIndex)
		|| !CurrentGrid->HexGridData.IsValidIndex(Defender->CurrentHexIndex)) return;

	const int32 Distance = CurrentGrid->GetHexDistance(Attacker->CurrentHexIndex, Defender->CurrentHexIndex);
	if (Defender->CanRetaliate(Distance)) Retaliator = Defender;
}

bool ATGPlayerController::ProcessRetaliation()
{
	ATGUnit* Defender = Retaliator.Get();
	if (bRetaliationStarted)
	{
		if (Defender && Defender->IsActionInProgress()) return true;

		bRetaliationStarted = false;
		Retaliator.Reset();
		if (FinishBattleIfDecided()) return true;
		if (!IsValid(ActiveUnit) || !ActiveUnit->IsCombatAlive())
		{
			ProcessNextUnitInQueue();
			return true;
		}
		return false;
	}

	if (!Defender) return false;
	if (!IsValid(ActiveUnit) || !ActiveUnit->IsCombatAlive() || !CurrentGrid)
	{
		Retaliator.Reset();
		return false;
	}
	bWasMoving = true;
	// The melee notify queues the response, but the attack montage still owns this turn.
	if (ActiveUnit->IsActionInProgress()) return true;

	const int32 Distance = CurrentGrid->GetHexDistance(ActiveUnit->CurrentHexIndex, Defender->CurrentHexIndex);
	if (Defender->CanRetaliate(Distance) && Defender->AttackTarget(ActiveUnit, Distance, EDamageType::Physical, true))
	{
		--Defender->CurrentRetaliations;
		bRetaliationStarted = true;
		return true;
	}
	Retaliator.Reset();
	return false;
}

void ATGPlayerController::OnUnitDefeated(ATGUnit* Unit)
{
	GlobalTurnQueue.Remove(Unit);
	// A lethal counter resolves through the existing battle outcome after the response ends.
	if (bRetaliationStarted || FinishBattleIfDecided()) return;
	if (ActiveUnit == Unit)
	{
		Retaliator.Reset();
		ActiveUnit = nullptr;
		ProcessNextUnitInQueue();
	}
}

bool ATGPlayerController::FinishBattleIfDecided()
{
	TArray<AActor*> FoundUnits;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGUnit::StaticClass(), FoundUnits);
	bool bPlayersAlive = false;
	bool bEnemiesAlive = false;
	for (const AActor* Actor : FoundUnits)
	{
		if (const auto* Unit = Cast<ATGUnit>(Actor); Unit && Unit->IsCombatAlive())
		{
			bPlayersAlive |= Unit->TeamID == 0;
			bEnemiesAlive |= Unit->TeamID == 1;
		}
	}
	if (bPlayersAlive && bEnemiesAlive) return false;

	Retaliator.Reset();
	ActiveUnit = nullptr;
	GlobalTurnQueue.Empty();
	bIsPlayerTurn = false;
	if (GEngine)
	{
		const FText Message = bPlayersAlive
			? NSLOCTEXT("CombatFeedback", "Victory", "ПЕРЕМОГА! Всі вороги знищені.")
			: NSLOCTEXT("CombatFeedback", "Defeat", "ГРА ЗАКІНЧЕНА! Всі ваші юніти загинули.");
		GEngine->AddOnScreenDebugMessage(-1, 100.0f, bPlayersAlive ? FColor::Green : FColor::Red, Message.ToString());
	}
	if (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>())
	{
		if (bPlayersAlive && !GI->IsCampaignBattle()) GI->AutoVictory();
		else GI->CheckBattleOutcome();
	}
	return true;
}

void ATGPlayerController::ExecuteAITurn()
{
	if (!CurrentGrid || !IsValid(ActiveUnit) || !ActiveUnit->IsCombatAlive()
		|| !CurrentGrid->HexGridData.IsValidIndex(ActiveUnit->CurrentHexIndex))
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
		if (Unit && Unit->TeamID == 0 && Unit->IsCombatAlive()
			&& CurrentGrid->HexGridData.IsValidIndex(Unit->CurrentHexIndex)) Players.Add(Unit);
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
			
			return; 
		}
		else
		{
			if (ActiveUnit->bIsRooted)
			{
				ActiveUnit->CurrentMovementPoints = 0;
				return;
			}
			CurrentGrid->HexGridData[ClosestPlayer->CurrentHexIndex].OccupyingUnit = nullptr;
			TArray<int32> FullPath = CurrentGrid->FindPath(ActiveUnit->CurrentHexIndex, ClosestPlayer->CurrentHexIndex);
			CurrentGrid->HexGridData[ClosestPlayer->CurrentHexIndex].OccupyingUnit = ClosestPlayer;

			if (FullPath.Num() > 0)
			{
				FullPath.RemoveAt(FullPath.Num() - 1); 

				// === ВИПРАВЛЕННЯ ДЛЯ ШІ: Розумний підрахунок кроків з урахуванням масла ===
				int32 StepsToTake = 0;
				int32 TotalMoveCost = 0;

				for (int32 PathIndex : FullPath)
				{
					// Перевіряємо ціну наступного гекса
					const int32 Cost = CurrentGrid->GetTileMoveCost(PathIndex);
					
					// Якщо ШІ вистачає ОД на цей крок - робимо його
					if (TotalMoveCost + Cost <= ActiveUnit->CurrentMovementPoints)
					{
						TotalMoveCost += Cost;
						StepsToTake++;
					}
					else
					{
						// ОД закінчилися, ШІ зупиняється перед маслом або в ньому
						break; 
					}
				}
				// ==============================================================
             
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

					// ШІ ТЕПЕР ВИТРАЧАЄ ЧЕСНУ КІЛЬКІСТЬ ОД!
					ActiveUnit->CurrentMovementPoints -= TotalMoveCost;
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
	if (!bIsPlayerTurn || !ActiveUnit || IsTurnActionPending()) return;
	ActiveUnit->CurrentMovementPoints = 0;
	ProcessNextUnitInQueue();
}

void ATGPlayerController::ActionSkill()
{
	if (!SelectedUnit || !bIsPlayerTurn || IsTurnActionPending()) return;
	CurrentActionState = EPlayerActionState::CastingSpell;
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Magenta, NSLOCTEXT("CombatFeedback", "PickSpellHex", "РЕЖИМ ЗАКЛИНАННЯ: Оберіть гекс!").ToString());
}

void ATGPlayerController::ActionDefend()
{
	if (!bIsPlayerTurn || !ActiveUnit || IsTurnActionPending()) return;

	// ПРОВЕРКА: Есть ли ОД для действия?
	if (ActiveUnit->CurrentMovementPoints < 1)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "DefendNeedsAP", "Недостатньо ОД для Оборони!").ToString());
		return;
	}

	ActiveUnit->DefenseRating += 5; 
	ActiveUnit->CurrentMovementPoints = 0; // Оборона тратит все ОД
	CurrentActionState = EPlayerActionState::Normal;
    
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Blue, NSLOCTEXT("CombatFeedback", "Defending", "Юніт в ОБОРОНІ (+5 Захисту)!").ToString());
	
	// Передаем ход следующему
	ProcessNextUnitInQueue(); 
}

void ATGPlayerController::ActionWait()
{
	if (!bIsPlayerTurn || !ActiveUnit || IsTurnActionPending()) return;

	// ПРОВЕРКА: Есть ли ОД для действия?
	if (ActiveUnit->CurrentMovementPoints < 1)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "WaitNeedsAP", "Недостатньо ОД для Очікування!").ToString());
		return;
	}

	if (ActiveUnit->bHasWaited)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "AlreadyWaited", "Юніт вже чекав у цьому раунді!").ToString());
		return;
	}

	ActiveUnit->bHasWaited = true;
	GlobalTurnQueue.Add(ActiveUnit); 
    
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Yellow, NSLOCTEXT("CombatFeedback", "Waiting", "Юніт ЧЕКАЄ (Перенесено в кінець черги)!").ToString());
    
	ActiveUnit = nullptr;
	ProcessNextUnitInQueue();
}

void ATGPlayerController::ActionRetreat()
{
	// Сбежать можно только в свой ход
	if (!bIsPlayerTurn || IsTurnActionPending()) return;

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
		GEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "FledBattle", "ВИ ВТЕКЛИ З ПОЛЯ БОЮ! Бій завершено.").ToString());
	}

	// TODO: В будущем здесь будет вызов функции для загрузки глобальной карты 
	// или открытия экрана с итогами боя (Game Over).
}
void ATGPlayerController::StartCastingSpell(FName SpellName)
{
	if (IsTurnActionPending()) return;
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
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, NSLOCTEXT("CombatFeedback", "SpellUnavailable", "Заклинання недоступне.").ToString());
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
		
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, NSLOCTEXT("CombatFeedback", "CastingCancelled", "Чаклунство скасовано!").ToString());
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
