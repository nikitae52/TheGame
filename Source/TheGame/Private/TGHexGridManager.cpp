// Fill out your copyright notice in the Description page of Project Settings.


#include "TGHexGridManager.h"
#include "DrawDebugHelpers.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TGUnit.h"

// Sets default values
ATGHexGridManager::ATGHexGridManager()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
	
	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    
	// Назначаем его корневым
	RootComponent = SceneRoot;
	HexMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("HexMeshComponent"));
	HexMeshComponent -> SetupAttachment(RootComponent);
	
	HighlightMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HighlightMeshComponent"));
	HighlightMeshComponent->SetupAttachment(RootComponent);
	
	WalkableHighlightMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("WalkableHighlightMeshComponent"));
	WalkableHighlightMeshComponent->SetupAttachment(RootComponent);
	// Вимикаємо колізію, щоб ці гекси не заважали мишці
	WalkableHighlightMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	ObstacleMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ObstacleMeshComponent"));
	ObstacleMeshComponent->SetupAttachment(RootComponent);
	ObstacleMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	PathMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PathMeshComponent"));
	PathMeshComponent->SetupAttachment(RootComponent);
	//PathMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Дуже важливо!
	//PathArrowMeshComponent->SetVisibility(false);
	PathArrowComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PathArrowComponent"));
	PathArrowComponent->SetupAttachment(RootComponent);
	
	SpellTargetMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SpellTargetMesh"));
	SpellTargetMesh->SetupAttachment(RootComponent);
	SpellTargetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Чтобы мышка не цеплялась за подсветку
}

void ATGHexGridManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

#if WITH_EDITOR
	FlushPersistentDebugLines(GetWorld());
#endif

	GenerateGrid();
}

// Called when the game starts or when spawned
void ATGHexGridManager::BeginPlay()
{
	Super::BeginPlay();

	// Безопасное применение настроек
	if (HighlightMeshComponent)
	{
		HighlightMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HighlightMeshComponent->SetVisibility(false);
	}
	if (PathArrowComponent)
	{
		PathArrowComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PathArrowComponent->SetVisibility(false);
	}
	if (PathMeshComponent)
	{
		PathMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (PathArrowComponent)
	{
		PathArrowComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	GenerateGrid();

	// 2. АВТОРЕЄСТРАЦІЯ ЮНІТІВ НА СТАРТІ ГРИ
	TArray<AActor*> FoundUnits;
	// Знаходимо всіх юнітів, яких ми розставили руками в редакторі
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATGUnit::StaticClass(), FoundUnits);

	for (AActor* Actor : FoundUnits)
	{
		ATGUnit* Unit = Cast<ATGUnit>(Actor);
		if (Unit)
		{
			int32 ClosestIndex = -1;
			float MinDist = MAX_FLT; // Початково задаємо максимальне значення

			// Шукаємо найближчий до юніта гекс
			for (int32 i = 0; i < HexGridData.Num(); ++i)
			{
				FTransform HexTransform;
				HexMeshComponent->GetInstanceTransform(i, HexTransform, true);
				
				// Вимірюємо дистанцію від розставленого юніта до центру гекса
				float Dist = FVector::DistSquared(Unit->GetActorLocation(), HexTransform.GetLocation());

				if (Dist < MinDist)
				{
					MinDist = Dist;
					ClosestIndex = i;
				}
			}

			// Якщо знайшли найближчий гекс
			if (ClosestIndex != -1)
			{
				// Примагнічуємо юніта рівно по центру цього гекса
				FTransform TargetTransform;
				HexMeshComponent->GetInstanceTransform(ClosestIndex, TargetTransform, true);
				Unit->SetActorLocation(TargetTransform.GetLocation() + FVector(0.0f, 0.0f, 20.0f));

				// РЕЄСТРУЄМО в пам'яті дошки!
				HexGridData[ClosestIndex].OccupyingUnit = Unit;
				Unit->CurrentHexIndex = ClosestIndex;
			}
		}
	}
}

FVector ATGHexGridManager::GetHexCorner(const FVector& Center, float Size, int32 CornerIndex)
{
	float AngleDeg = 60.0f * CornerIndex;
	float AngleRad = FMath::DegreesToRadians(AngleDeg);
	
	return FVector(
			Center.X + Size * FMath::Cos(AngleRad),
				Center.Y + Size * FMath::Sin(AngleRad),
				Center.Z
	);
}

void ATGHexGridManager::HighlightHex(int32 Index)
{
	if (!HighlightMeshComponent) return;	
	if (Index<0)
	{
		HighlightMeshComponent->SetVisibility(false);
		return;
	}
	if (HexMeshComponent && Index< HexMeshComponent->GetInstanceCount())
	{
		FTransform InstanceTransform;
		
		HexMeshComponent->GetInstanceTransform(Index, InstanceTransform, true);
		
		HighlightMeshComponent->SetWorldLocation(InstanceTransform.GetLocation()+FVector(0.0f, 0.0f, 5.0f), false, nullptr, ETeleportType::TeleportPhysics);
		HighlightMeshComponent->SetVisibility(true);
	}
}

int32 ATGHexGridManager::GetHexDistance(int32 IndexA, int32 IndexB)
{
	// Защита от выхода за пределы массива
	if (IndexA < 0 || IndexA >= HexGridData.Num() || IndexB < 0 || IndexB >= HexGridData.Num()) return 999;

	FHexTileData TileA = HexGridData[IndexA];
	FHexTileData TileB = HexGridData[IndexB];

	// Конвертируем Q и R в кубические координаты (ось Z вычисляется как -X -Y)
	int32 X1 = TileA.Q;
	int32 Y1 = TileA.R;
	int32 Z1 = -X1 - Y1;

	int32 X2 = TileB.Q;
	int32 Y2 = TileB.R;
	int32 Z2 = -X2 - Y2;

	// Расстояние — это максимальная разница по одной из трех осей
	int32 DistX = FMath::Abs(X1 - X2);
	int32 DistY = FMath::Abs(Y1 - Y2);
	int32 DistZ = FMath::Abs(Z1 - Z2);

	return FMath::Max3(DistX, DistY, DistZ);
}
// Called every frame
// void ATGHexGridManager::Tick(float DeltaTime)
// {
// 	Super::Tick(DeltaTime);
//
// }

void ATGHexGridManager::ClearWalkableHexes()
{
	if (WalkableHighlightMeshComponent)
	{
		WalkableHighlightMeshComponent->ClearInstances();
	}
	CurrentReachableHexes.Empty();
}

void ATGHexGridManager::ShowWalkableHexes(int32 CenterIndex, int32 Range)
{
	ClearWalkableHexes();
	
	if (!WalkableHighlightMeshComponent || !HexMeshComponent) return;
	if (CenterIndex < 0 || CenterIndex >= HexGridData.Num()) return;

	// 6 аксиальных направлений для flat-topped гексов
	const FIntPoint Directions[6] = {
		FIntPoint(1, 0),   FIntPoint(1, -1),  FIntPoint(0, -1),
		FIntPoint(-1, 0),  FIntPoint(-1, 1),  FIntPoint(0, 1)
	};

	// Мап для хранения посещенных клеток и расстояния до них: <Индекс Клетки, Дистанция шагов>
	TMap<int32, int32> Visited;
	// Очередь для обхода (используем TArray как простую очередь)
	TArray<int32> Queue;

	// Инициализируем стартовую позицию
	Queue.Add(CenterIndex);
	Visited.Add(CenterIndex, 0);

	// Основной цикл BFS
	while (Queue.Num() > 0)
	{
		int32 CurrentIndex = Queue[0];
		Queue.RemoveAt(0); // Удаляем первый элемент

		int32 CurrentDist = Visited[CurrentIndex];

		// Если мы уже достигли предела дальности хода, не проверяем соседей этой клетки
		if (CurrentDist >= Range) continue;

		FHexTileData CurrentTile = HexGridData[CurrentIndex];

		// Проверяем всех 6 соседей
		for (int32 i = 0; i < 6; i++)
		{
			int32 NeighborQ = CurrentTile.Q + Directions[i].X;
			int32 NeighborR = CurrentTile.R + Directions[i].Y;

			int32 NeighborIndex = GetTileIndexByCoords(NeighborQ, NeighborR);

			// Если сосед существует в пределах карты
			if (NeighborIndex != -1)
			{
				// Проверяем, проходим ли сосед (нет ли там препятствий или других юнитов)
				bool bIsTileWalkable = HexGridData[NeighborIndex].bIsWalkable && 
									   (HexGridData[NeighborIndex].OccupyingUnit == nullptr);

				// Если клетка проходима и мы её еще не посещали
				if (bIsTileWalkable && !Visited.Contains(NeighborIndex))
				{
					Visited.Add(NeighborIndex, CurrentDist + 1);
					Queue.Add(NeighborIndex);
					
					// ЗАПОМИНАЕМ, ЧТО СЮДА МОЖНО ДОЙТИ
					CurrentReachableHexes.Add(NeighborIndex);
				}
			}
		}
	}

	// Отрисовываем синие гексы во всех найденных точках (кроме центральной, где стоит юнит)
	for (auto& Elem : Visited)
	{
		int32 TileIndex = Elem.Key;
		if (TileIndex == CenterIndex) continue;

		FTransform InstanceTransform;
		HexMeshComponent->GetInstanceTransform(TileIndex, InstanceTransform, false);
		
		InstanceTransform.SetLocation(InstanceTransform.GetLocation() + FVector(0.0f, 0.0f, 2.0f));
		WalkableHighlightMeshComponent->AddInstance(InstanceTransform);
	}
	
	// В конце функции ShowWalkableHexes
	if (GEngine) 
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
			FString::Printf(TEXT("Алгоритм нашел доступных клеток: %d"), Visited.Num()));
	}
}

int32 ATGHexGridManager::GetTileIndexByCoords(int32 Q, int32 R)
{
	// Просто перебираем массив в поиске нужных координат
	// Для маленьких карт этого достаточно, для гигантских потом сделаем TMap
	for (int32 i = 0; i < HexGridData.Num(); i++)
	{
		if (HexGridData[i].Q == Q && HexGridData[i].R == R)
		{
			return i;
		}
	}
	return -1; // Клетка не найдена (вышли за пределы карты)
}

void ATGHexGridManager::GenerateGrid()
{
	// Добавляем небольшой зазор между гексами (например, 2 единицы)
	if (ObstacleMeshComponent)
	{
		ObstacleMeshComponent->ClearInstances();
	}
	if (HexMeshComponent)
	{
		HexMeshComponent->ClearInstances();
	}
	HexGridData.Empty();
	
	float Spacing = 2.0f; 
	float EffectiveHexSize = HexSize + Spacing;

	float Width = EffectiveHexSize * 2.0f;
	float Height = FMath::Sqrt(3.0f) * EffectiveHexSize;

	for (int32 q = 0; q < GridWidth; q++)
	{
		int32 r_offset = q >> 1; 
		for (int32 r = -r_offset; r < GridHeight - r_offset; r++)
		{
			float XPos = q * (Width * 0.75f);
			float YPos = (r + q * 0.5f) * Height;

			// Поскольку HexMeshComponent прикреплен к нашему эктору, 
			// нам нужны только локальные координаты (без GetActorLocation)
			FTransform InstanceTransform;
			InstanceTransform.SetLocation(FVector(XPos, YPos, 0.0f));

			// Добавляем 3D-модель гекса в эту точку
			if (HexMeshComponent)
			{
				HexMeshComponent->AddInstance(InstanceTransform);
				
				FHexTileData NewTile;
				NewTile.Q = q;
				NewTile.R = r;

				// Генерируем препятствие с шансом 15%.
				// (q == 0 && r == 0) — защита, чтобы клетка 0,0 всегда была свободна для тестов
				if (FMath::FRand() < ObstacleChance && !(q == 0 && r == 0))
				{
					NewTile.bIsWalkable = false;
					if (ObstacleMeshComponent)
					{
						// Спавним препятствие в этой же точке
						ObstacleMeshComponent->AddInstance(InstanceTransform);
					}
				}
				else
				{
					NewTile.bIsWalkable = true;
				}
             
				HexGridData.Add(NewTile);
				
			}
		}
	}
}
void ATGHexGridManager::ClearPath()
{
	if (PathMeshComponent)
	{
		PathMeshComponent->ClearInstances();
	}
	if (PathArrowComponent)
	{
		PathArrowComponent->SetVisibility(false);
	}
}

void ATGHexGridManager::DrawPath(const TArray<int32>& Path, int32 StartIndex)
{
	ClearPath();
	if (!PathMeshComponent || !HexMeshComponent || Path.Num() == 0) return;

	// Создаем полный массив точек, начиная от ног юнита
	TArray<int32> FullPath;
	FullPath.Add(StartIndex);
	FullPath.Append(Path);

	// Строим отрезки линий между гексами
	for (int32 i = 0; i < FullPath.Num() - 1; ++i)
	{
		FTransform StartTransform, EndTransform;
		HexMeshComponent->GetInstanceTransform(FullPath[i], StartTransform, false);
		HexMeshComponent->GetInstanceTransform(FullPath[i + 1], EndTransform, false);

		FVector StartLoc = StartTransform.GetLocation();
		FVector EndLoc = EndTransform.GetLocation();

		FVector Direction = EndLoc - StartLoc;
		float Distance = Direction.Size();
		FRotator Rotation = Direction.Rotation();
		FVector Midpoint = StartLoc + (Direction * 0.5f);

		FTransform SegmentTransform;
		// Приподнимаем линию над полем
		SegmentTransform.SetLocation(Midpoint + FVector(0.0f, 0.0f, 12.0f));
		SegmentTransform.SetRotation(Rotation.Quaternion());

		// МАСШТАБИРОВАНИЕ:
		// Стандартные ассеты UE (куб/цилиндр) имеют базовую длину 100 единиц.
		// Делим расстояние между гексами на 100, чтобы отрезок растянулся ровно от центра до центра.
		// Y и Z (0.1f) задают толщину нашей линии маршрута.
		SegmentTransform.SetScale3D(FVector(Distance / 100.0f, 0.1f, 0.1f));

		PathMeshComponent->AddInstance(SegmentTransform);
	}

	// СТАВИМ СТРЕЛОЧКУ НА НАПРАВЛЕНИЕ ПОСЛЕДНЕГО ШАГА
	if (FullPath.Num() >= 2)
	{
		int32 LastTile = FullPath[FullPath.Num() - 1];
		int32 PenultimateTile = FullPath[FullPath.Num() - 2]; // Предпоследний гекс

		FTransform LastTransform, PenultimateTransform;
		HexMeshComponent->GetInstanceTransform(LastTile, LastTransform, false);
		HexMeshComponent->GetInstanceTransform(PenultimateTile, PenultimateTransform, false);

		FVector LastLoc = LastTransform.GetLocation();
		FVector PenultimateLoc = PenultimateTransform.GetLocation();

		// Разворачиваем стрелку по направлению последнего движения
		FRotator ArrowRotation = (LastLoc - PenultimateLoc).Rotation();
		
		ArrowRotation.Pitch -= 90.0f;

		if (PathArrowComponent)
		{
			// Ставим стрелочку в центр финального гекса
			PathArrowComponent->SetRelativeLocation(LastLoc + FVector(0.0f, 0.0f, 15.0f));
			PathArrowComponent->SetRelativeRotation(ArrowRotation);
			PathArrowComponent->SetVisibility(true);
		}
	}
}

TArray<int32> ATGHexGridManager::FindPath(int32 StartIndex, int32 TargetIndex)
{
	TArray<int32> Path;
	
	// Перевірка на дурниці
	if (StartIndex < 0 || TargetIndex < 0 || StartIndex >= HexGridData.Num() || TargetIndex >= HexGridData.Num()) return Path;
	if (StartIndex == TargetIndex) return Path;
	
	// Якщо фінальна точка — це стіна або інший юніт, туди неможливо дійти
	if (!HexGridData[TargetIndex].bIsWalkable || HexGridData[TargetIndex].OccupyingUnit != nullptr) return Path;

	TArray<int32> OpenSet;
	OpenSet.Add(StartIndex);

	TMap<int32, int32> CameFrom; // Пам'ять про те, звідки ми прийшли у кожну клітинку
	TMap<int32, int32> GScore;
	GScore.Add(StartIndex, 0);

	TMap<int32, int32> FScore;
	FScore.Add(StartIndex, GetHexDistance(StartIndex, TargetIndex));

	const FIntPoint Directions[6] = {
		FIntPoint(1, 0), FIntPoint(1, -1), FIntPoint(0, -1),
		FIntPoint(-1, 0), FIntPoint(-1, 1), FIntPoint(0, 1)
	};

	while (OpenSet.Num() > 0)
	{
		// Шукаємо вузол з найменшим FScore
		int32 Current = OpenSet[0];
		int32 CurrentIdx = 0;
		for (int32 i = 1; i < OpenSet.Num(); ++i)
		{
			int32 Node = OpenSet[i];
			if (FScore.Contains(Node) && FScore[Node] < FScore[Current])
			{
				Current = Node;
				CurrentIdx = i;
			}
		}

		// Якщо дійшли до цілі — відновлюємо шлях з кінця на початок
		if (Current == TargetIndex)
		{
			int32 CurrNode = TargetIndex;
			while (CameFrom.Contains(CurrNode))
			{
				Path.Insert(CurrNode, 0); // Вставляємо на початок масиву
				CurrNode = CameFrom[CurrNode];
			}
			return Path; 
		}

		OpenSet.RemoveAt(CurrentIdx);
		FHexTileData CurrentTile = HexGridData[Current];

		// Перевіряємо сусідів
		for (int32 i = 0; i < 6; i++)
		{
			int32 NeighborQ = CurrentTile.Q + Directions[i].X;
			int32 NeighborR = CurrentTile.R + Directions[i].Y;
			int32 NeighborIndex = GetTileIndexByCoords(NeighborQ, NeighborR);

			if (NeighborIndex != -1)
			{
				bool bWalkable = HexGridData[NeighborIndex].bIsWalkable && (HexGridData[NeighborIndex].OccupyingUnit == nullptr);
				if (!bWalkable) continue; // Ігноруємо каміння та інших юнітів

				int32 TentativeGScore = GScore[Current] + 1; // Крок на сусідній гекс завжди коштує 1

				if (!GScore.Contains(NeighborIndex) || TentativeGScore < GScore[NeighborIndex])
				{
					// Знайшли кращий шлях до цього сусіда!
					CameFrom.Add(NeighborIndex, Current);
					GScore.Add(NeighborIndex, TentativeGScore);
					FScore.Add(NeighborIndex, TentativeGScore + GetHexDistance(NeighborIndex, TargetIndex));

					if (!OpenSet.Contains(NeighborIndex))
					{
						OpenSet.Add(NeighborIndex);
					}
				}
			}
		}
	}
	return Path; // Шлях не знайдено (наприклад, ціль оточена стінами)
}
void ATGHexGridManager::HighlightSpellTargets(const TArray<int32>& TargetIndices)
{
	ClearSpellTargets(); // Очищаем старые

	for (int32 Index : TargetIndices)
	{
		// 1. Создаем пустой трансформ для чтения данных
		FTransform HexTransform;
       
		// 2. Читаем реальные координаты гекса напрямую из визуальной сетки
		if (HexMeshComponent && HexMeshComponent->GetInstanceTransform(Index, HexTransform, false))
		{
			FVector HexLoc = HexTransform.GetLocation();
           
			// 3. Немного приподнимаем над землей (Z + 5.0f), чтобы избежать мерцания текстур (Z-fighting)
			FTransform InstanceTransform;
			InstanceTransform.SetLocation(HexLoc + FVector(0.0f, 0.0f, 5.0f)); 
           
			// 4. Добавляем фиолетовый инстанс магии
			SpellTargetMesh->AddInstance(InstanceTransform);
		}
	}
}

void ATGHexGridManager::ClearSpellTargets()
{
	if (SpellTargetMesh)
	{
		SpellTargetMesh->ClearInstances();
	}
}