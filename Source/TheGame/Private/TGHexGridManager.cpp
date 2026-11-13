// Fill out your copyright notice in the Description page of Project Settings.


#include "TGHexGridManager.h"
#include "Battle/TGBattleWorldSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/DecalComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "TGUnit.h"
#include "Misc/OutputDeviceNull.h"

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
	
	GridLinesMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GridLinesMeshComponent"));
	GridLinesMeshComponent->SetupAttachment(RootComponent);
	GridLinesMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Линии не должны перехватывать клики мыши!
	
	GridLinesMeshComponent->SetCastShadow(false);
	
	//HighlightLinesComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("HighlightMeshComponent"));
	//HighlightLinesComponent->SetupAttachment(RootComponent);
	
	//WalkableHighlightMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("WalkableHighlightMeshComponent"));
	//WalkableHighlightMeshComponent->SetupAttachment(RootComponent);
	// Вимикаємо колізію, щоб ці гекси не заважали мишці
	//WalkableHighlightMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	// ObstacleMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ObstacleMeshComponent"));
	// ObstacleMeshComponent->SetupAttachment(RootComponent);
	// ObstacleMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	//
	// ObstacleMeshComponent->SetReceivesDecals(false);
	
	PathMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PathMeshComponent"));
	PathMeshComponent->SetupAttachment(RootComponent);
	//PathMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Дуже важливо!
	//PathArrowMeshComponent->SetVisibility(false);
	PathArrowComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PathArrowComponent"));
	PathArrowComponent->SetupAttachment(RootComponent);
	
	//SpellTargetMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SpellTargetMesh"));
	//SpellTargetMesh->SetupAttachment(RootComponent);
	//SpellTargetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Чтобы мышка не цеплялась за подсветку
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
	if (HexMeshComponent)
	{
		HexMeshComponent->SetHiddenInGame(true); 
	}
	
	// Безопасное применение настроек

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
	if (const auto* Battle = GetWorld()->GetSubsystem<UTGBattleWorldSubsystem>(); Battle && Battle->IsManagedBattle()) return;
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
				// ДОБАВЛЕНО: Игнорируем пропасти И гексы, которые УЖЕ заняты другими юнитами!
				if (!HexGridData[i].bIsWalkable || HexGridData[i].OccupyingUnit != nullptr) continue;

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
	// Добавлено +30.0f градусов. Именно это делает гекс направленным УГЛОМ ВВЕРХ (Pointy-topped)
	float AngleDeg = 60.0f * CornerIndex + 30.0f;
	float AngleRad = FMath::DegreesToRadians(AngleDeg);
	
	return FVector(
		Center.X + Size * FMath::Cos(AngleRad),
		Center.Y + Size * FMath::Sin(AngleRad),
		Center.Z
	);
}


void ATGHexGridManager::HighlightHex(int32 Index)
{
	ClearDecals(ActiveHoverDecals); // Очищаем старую подсветку мыши
	if (Index >= 0)
	{
		SpawnHexDecal(Index, ActiveHoverDecals, HoverDecalMaterial);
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
	ClearDecals(ActiveWalkableDecals);
	CurrentReachableHexes.Empty();
}

void ATGHexGridManager::ShowWalkableHexes(int32 CenterIndex, int32 Range)
{
	ClearWalkableHexes();
	
	if (!HexMeshComponent) return;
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
				if (bIsTileWalkable)
				{
					// Замени старую строку на эту (в ShowWalkableHexes и в FindPath)
					int32 MoveCost = (HexGridData[NeighborIndex].SurfaceType == EHexSurfaceType::Oil || 
				  HexGridData[NeighborIndex].SurfaceType == EHexSurfaceType::PoisonOil ||
				  HexGridData[NeighborIndex].SurfaceType == EHexSurfaceType::PoisonOil_Fire) ? 2 : 1;
					int32 NewDist = CurrentDist + MoveCost;

					// Если нам хватает ОД, И (мы тут еще не были ИЛИ нашли путь дешевле)
					if (NewDist <= Range && (!Visited.Contains(NeighborIndex) || NewDist < Visited[NeighborIndex]))
					{
						Visited.Add(NeighborIndex, NewDist);
						Queue.Add(NeighborIndex);
						CurrentReachableHexes.Add(NeighborIndex);
					}
				}
			}
		}
	}

	// Отрисовываем синие гексы во всех найденных точках (кроме центральной, где стоит юнит)
	for (auto& Elem : Visited)
	{
		int32 TileIndex = Elem.Key;
		if (TileIndex == CenterIndex) continue;

		// ДОБАВЛЕНО: Спавним синюю декаль вместо старой 3D-линии
		SpawnHexDecal(TileIndex, ActiveWalkableDecals, WalkableDecalMaterial);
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
	//if (ObstacleMeshComponent) ObstacleMeshComponent->ClearInstances();
	ClearDecals(ActiveObstacleDecals);
	if (HexMeshComponent) HexMeshComponent->ClearInstances(); // Логические центры
	if (GridLinesMeshComponent) GridLinesMeshComponent->ClearInstances(); // Визуальные линии
	HexGridData.Empty();

	TArray<int32> PendingObstacles;
	
	float Spacing = 2.0f; 
	float EffectiveHexSize = HexSize + Spacing;
	float Width = FMath::Sqrt(3.0f) * EffectiveHexSize;
	float Height = EffectiveHexSize * 2.0f;

	FCollisionQueryParams TraceParams;
	TraceParams.bTraceComplex = true;
	TraceParams.AddIgnoredActor(this); 

	for (int32 q = 0; q < GridWidth; q++)
	{
		int32 r_offset = q >> 1; 
		for (int32 r = -r_offset; r < GridHeight - r_offset; r++)
		{
			float XPos = (q + r * 0.5f) * Width;
			float YPos = r * (Height * 0.75f);

			FVector CenterLocal(XPos, YPos, 0.0f);
			FVector CenterWorld = GetActorTransform().TransformPosition(CenterLocal);
			
			FVector RayStart = CenterWorld + FVector(0.0f, 0.0f, 10000.0f);
			FVector RayEnd = CenterWorld - FVector(0.0f, 0.0f, 10000.0f);
			FHitResult CenterHit;

			FHexTileData NewTile;
			NewTile.Q = q;
			NewTile.R = r;

			bool bHitCenter = GetWorld()->LineTraceSingleByChannel(CenterHit, RayStart, RayEnd, ECC_Visibility, TraceParams);
			
			// === НОВАЯ ЛОГИКА: ПРОВЕРКА ЦЕЛОСТНОСТИ ГЕКСА ===
			bool bIsHexFullyValid = false;
			FVector ActualCenterLoc = CenterWorld;
			FVector ActualNormal = FVector::UpVector;
			TArray<FVector> ValidCornerPoints; // Храним точки для отрисовки линий

			if (bHitCenter && CenterHit.ImpactNormal.Z >= 0.7f)
			{
				ActualCenterLoc = CenterHit.ImpactPoint;
				ActualNormal = CenterHit.ImpactNormal;
				bIsHexFullyValid = true; // Предварительно считаем гекс целым

				// Проверяем все 6 углов!
				for (int32 i = 0; i < 6; i++)
				{
					FVector CornerLocal = GetHexCorner(CenterLocal, EffectiveHexSize, i);
					FVector CornerWorld = GetActorTransform().TransformPosition(CornerLocal);
					
					FHitResult CornerHit;
					bool bHitCorner = GetWorld()->LineTraceSingleByChannel(CornerHit, CornerWorld + FVector(0, 0, 10000.f), CornerWorld - FVector(0, 0, 10000.f), ECC_Visibility, TraceParams);

					// 1. Угол улетел в бездну или уперся в отвесную стену
					if (!bHitCorner || CornerHit.ImpactNormal.Z < 0.7f)
					{
						bIsHexFullyValid = false;
						break; 
					}
					
					// 2. Угол упал с обрыва (разница высот с центром больше допустимой)
					// Допуск EffectiveHexSize * 1.2 позволяет гексу лежать на склонах, но не падать с уступов
					float HeightDiff = FMath::Abs(CornerHit.ImpactPoint.Z - ActualCenterLoc.Z);
					if (HeightDiff > EffectiveHexSize * 1.2f) 
					{
						bIsHexFullyValid = false;
						break; 
					}

					ValidCornerPoints.Add(CornerHit.ImpactPoint);
				}
			}

			FTransform InstanceTransform;

			if (bIsHexFullyValid)
			{
				NewTile.WorldLocation = ActualCenterLoc;
				NewTile.SurfaceNormal = ActualNormal;
				NewTile.bIsWalkable = true;
				
				NewTile.CornerPoints = ValidCornerPoints;
				
				FVector LocalImpact = GetActorTransform().InverseTransformPosition(ActualCenterLoc);
				FVector LocalNormal = GetActorTransform().InverseTransformVectorNoScale(ActualNormal);

				InstanceTransform.SetLocation(LocalImpact + FVector(0.0f, 0.0f, 2.0f));
				
				// 1. Считаем базовый наклон по рельефу горы
				FQuat SurfaceRot = FRotationMatrix::MakeFromZX(LocalNormal, FVector(1.0f, 0.0f, 0.0f)).ToQuat();
				
				// 2. Доворачиваем саму 3D-модель на 30 градусов, чтобы углы совпали с линиями
				FQuat ModelOffset = FRotator(0.0f, 30.0f, 0.0f).Quaternion(); 
				InstanceTransform.SetRotation(SurfaceRot * ModelOffset);

				// Регистрируем невидимый центр для мышки
				if (HexMeshComponent) HexMeshComponent->AddInstance(InstanceTransform);

				// Спавн препятствий
				const auto* BattleSetup = GetWorld()->GetSubsystem<UTGBattleWorldSubsystem>();
				const bool bProtectedStart = BattleSetup && BattleSetup->ProtectsHex(this, q, r);
				if (!bProtectedStart && FMath::FRand() < ObstacleChance && !(q == 0 && r == 0))
				{
					NewTile.bIsWalkable = false;
					NewTile.bIsRandomObstacle = true;
					//if (ObstacleMeshComponent) ObstacleMeshComponent->AddInstance(InstanceTransform);
					PendingObstacles.Add(HexGridData.Num());
				}

				// --- РИСУЕМ 6 ИДЕАЛЬНЫХ ЛИНИЙ ---
				if (GridLinesMeshComponent && ValidCornerPoints.Num() == 6)
             {
                for (int32 i = 0; i < 6; i++)
                {
                   FVector PointA = ValidCornerPoints[i];
                   FVector PointB = ValidCornerPoints[(i + 1) % 6]; // Замыкаем 6-ю точку с 1-й

                   // Ищем математический центр между углами
                   FVector MathMidPoint = PointA + (PointB - PointA) * 0.5f;

                   // Бросаем луч в центр грани, чтобы найти высоту холма
                   FHitResult MidHit;
                   GetWorld()->LineTraceSingleByChannel(MidHit, MathMidPoint + FVector(0, 0, 10000.f), MathMidPoint - FVector(0, 0, 10000.f), ECC_Visibility, TraceParams);

                   FVector ActualMidPoint = MidHit.bBlockingHit ? MidHit.ImpactPoint : MathMidPoint;

                   // Лямбда для отрисовки отрезка
                   auto DrawSegment = [&](FVector Start, FVector End)
                   {
                      FVector Direction = End - Start;
                      float Distance = Direction.Size();
                      FVector SegmentMidPoint = Start + (Direction * 0.5f);

                      FVector LocalMidPoint = GetActorTransform().InverseTransformPosition(SegmentMidPoint);
                      FVector LocalDirection = GetActorTransform().InverseTransformVectorNoScale(Direction);

                      FTransform EdgeTransform;
                      // Приподнимаем линии чуть выше, чтобы не проваливались в текстуры
                      EdgeTransform.SetLocation(LocalMidPoint + FVector(0.0f, 0.0f, 3.0f));
                      EdgeTransform.SetRotation(LocalDirection.Rotation().Quaternion());
                      EdgeTransform.SetScale3D(FVector(Distance / 100.0f, 0.04f, 0.04f));

                      GridLinesMeshComponent->AddInstance(EdgeTransform);
                   };

                   // Рисуем два отрезка (линия сгибается на горбике)
                   DrawSegment(PointA, ActualMidPoint);
                   DrawSegment(ActualMidPoint, PointB);
                }
             }
			}
			else
			{
				// Гекс висит над обрывом — игнорируем его для отрисовки линий
				NewTile.WorldLocation = CenterWorld;
				NewTile.SurfaceNormal = FVector::UpVector;
				NewTile.bIsWalkable = false;

				// ДОБАВЛЕНО: Спавним "пустышку" глубоко под землю. 
				// Это гарантирует, что индексы (Hit.Item) и HexGridData.Num() будут совпадать 1 к 1!
				FTransform DummyTransform;
				DummyTransform.SetLocation(FVector(0.0f, 0.0f, -10000.0f));
				DummyTransform.SetScale3D(FVector(0.01f, 0.01f, 0.01f));
				
				if (HexMeshComponent) HexMeshComponent->AddInstance(DummyTransform);
			}

			HexGridData.Add(NewTile);
		}
	}
	
	for (int32 ObsIndex : PendingObstacles)
	{
		SpawnHexDecal(ObsIndex, ActiveObstacleDecals, ObstacleDecalMaterial);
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

				// Замени старую строку на эту (в ShowWalkableHexes и в FindPath)
				int32 MoveCost = (HexGridData[NeighborIndex].SurfaceType == EHexSurfaceType::Oil || HexGridData[NeighborIndex].SurfaceType == EHexSurfaceType::PoisonOil) ? 2 : 1;
				int32 TentativeGScore = GScore[Current] + MoveCost;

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
	ClearSpellTargets(); 
	for (int32 Index : TargetIndices)
	{
		SpawnHexDecal(Index, ActiveSpellDecals, SpellDecalMaterial);
	}
}

void ATGHexGridManager::ClearSpellTargets()
{
	ClearDecals(ActiveSpellDecals);
}

void ATGHexGridManager::ClearDecals(TArray<UDecalComponent*>& DecalArray)
{
	for (UDecalComponent* Decal : DecalArray)
	{
		if (Decal)
		{
			Decal->DestroyComponent(); // Уничтожаем проектор
		}
	}
	DecalArray.Empty();
}

void ATGHexGridManager::SpawnHexDecal(int32 HexIndex, TArray<UDecalComponent*>& DecalArray, UMaterialInterface* DecalMat)
{
	if (HexIndex < 0 || HexIndex >= HexGridData.Num() || !DecalMat) return;

	FHexTileData& Tile = HexGridData[HexIndex];

	UDecalComponent* NewDecal = NewObject<UDecalComponent>(this);
	NewDecal->SetDecalMaterial(DecalMat);
	
	// DecalSize использует полурасширения (Half-Extents).
	// X = Глубина проекции (200 хватит на любые холмы)
	// Y и Z = Размер квадрата проекции (HexSize идеально покрывает шестиугольник)
	NewDecal->DecalSize = FVector(200.0f, HexSize, HexSize);

	// Направляем проектор строго вниз в землю (Pitch = -90)
	// Доворачиваем Yaw на 30 градусов, чтобы углы гекса совпали с математикой
	NewDecal->SetWorldLocationAndRotation(Tile.WorldLocation, FRotator(-90.0f, 30.0f, 0.0f));
	
	NewDecal->RegisterComponent();
	NewDecal->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
	
	DecalArray.Add(NewDecal);
}
// Найди функцию SetHexSurface и добавь туда работу с ActiveSurfaceActors

void ATGHexGridManager::SetHexSurface(int32 HexIndex, EHexSurfaceType NewSurface, int32 Duration, const TArray<TSubclassOf<UTGEffect>>& EffectClasses)
{
	if (HexIndex < 0 || HexIndex >= HexGridData.Num()) return;

	// 1. Очищаем старые плоские декали
	if (SurfaceDecals.Contains(HexIndex))
	{
		if (SurfaceDecals[HexIndex]) SurfaceDecals[HexIndex]->DestroyComponent();
		SurfaceDecals.Remove(HexIndex);
	}
	
	// 2. Очищаем старые сырые Ниагары (оставляем для совместимости со старым кодом)
	if (ActiveSurfaceVFX.Contains(HexIndex))
	{
		if (ActiveSurfaceVFX[HexIndex]) 
		{
			ActiveSurfaceVFX[HexIndex]->SetAutoDestroy(true);
			ActiveSurfaceVFX[HexIndex]->DeactivateImmediate(); 
		}
		ActiveSurfaceVFX.Remove(HexIndex);
	}

	// === НОВОЕ: ОЧИЩАЕМ СТАРУЮ ЛУЖУ-АКТОРА ===
	if (ActiveSurfaceActors.Contains(HexIndex))
	{
		if (ActiveSurfaceActors[HexIndex])
		{
			// Если это наша вода, запускаем ей анимацию высыхания!
			FOutputDeviceNull ar;
			// Пытаемся вызвать кастомный ивент. Если его нет, он просто проигнорируется.
			ActiveSurfaceActors[HexIndex]->CallFunctionByNameWithArguments(TEXT("DryUpAndDestroy"), ar, nullptr, true);
			
			// Мы не делаем Destroy() сразу! Актор сам удалится, когда доиграет Timeline.
		}
		ActiveSurfaceActors.Remove(HexIndex);
	}

	// Записываем логику в гекс
	HexGridData[HexIndex].SurfaceType = NewSurface;
	HexGridData[HexIndex].SurfaceDuration = Duration;
	HexGridData[HexIndex].SurfaceEffectClasses = EffectClasses;

	// 3. Спавн Декалей
	//if (SurfaceMaterials.Contains(NewSurface) && SurfaceMaterials[NewSurface] != nullptr)
	//{
//		UDecalComponent* NewDecal = NewObject<UDecalComponent>(this);
//		NewDecal->SetDecalMaterial(SurfaceMaterials[NewSurface]);
//		NewDecal->DecalSize = FVector(200.0f, HexSize, HexSize);
//		NewDecal->SetWorldLocationAndRotation(HexGridData[HexIndex].WorldLocation, FRotator(-90.0f, 30.0f, 0.0f));
//		NewDecal->RegisterComponent();
//		NewDecal->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
//		SurfaceDecals.Add(HexIndex, NewDecal);
//	}

	// 4. Спавн старых сырых Ниагар
	if (SurfaceVFX.Contains(NewSurface) && SurfaceVFX[NewSurface] != nullptr)
	{
		FVector ElevatedLocation = HexGridData[HexIndex].WorldLocation + FVector(0.0f, 0.0f, 15.0f);
		UNiagaraComponent* NiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
			SurfaceVFX[NewSurface], RootComponent, NAME_None, 
			ElevatedLocation, FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition, false
		);
		ActiveSurfaceVFX.Add(HexIndex, NiagaraComp);
	}

	// === 5. НОВОЕ: СПАВН АКТОРОВ ПОВЕРХНОСТЕЙ (Наша умная лужа) ===
	if (SurfaceActors.Contains(NewSurface) && SurfaceActors[NewSurface] != nullptr)
	{
		FVector ElevatedLocation = HexGridData[HexIndex].WorldLocation + FVector(0.0f, 0.0f, 10.0f); // Чуть приподнимаем лужу
		AActor* SpawnedActor = GetWorld()->SpawnActor<AActor>(SurfaceActors[NewSurface], ElevatedLocation, FRotator::ZeroRotator);
		
		if (SpawnedActor)
		{
			ActiveSurfaceActors.Add(HexIndex, SpawnedActor);
		}
	}
}

void ATGHexGridManager::UpdateSurfaces()
{
	for (int32 i = 0; i < HexGridData.Num(); i++)
	{
		// 1. СТАНДАРТНОЕ ОБНОВЛЕНИЕ ЛУЖ НА ЗЕМЛЕ
		if (HexGridData[i].SurfaceType != EHexSurfaceType::Normal)
		{
			HexGridData[i].SurfaceDuration--; 
			
			if (HexGridData[i].SurfaceDuration <= 0) 
			{
				SetHexSurface(i, EHexSurfaceType::Normal, 0, TArray<TSubclassOf<UTGEffect>>());
			}
		}

		// 2. ОБНОВЛЕНИЕ ТУЧ В НЕБЕ
		if (HexGridData[i].CloudDuration > 0)
		{
			HexGridData[i].CloudDuration--;
			
			// Если время вышло, просим тучу красиво умереть
			if (HexGridData[i].CloudDuration <= 0 && HexGridData[i].ActiveCloudActor)
			{
				// Вызывает Custom Event "FadeAndDestroy" внутри Блюпринта тучи
				FOutputDeviceNull ar;
				HexGridData[i].ActiveCloudActor->CallFunctionByNameWithArguments(TEXT("FadeAndDestroy"), ar, nullptr, true);

				HexGridData[i].ActiveCloudActor = nullptr;
			}
		}
	}
}

void ATGHexGridManager::FreezeWaterToIce(int32 HexIndex, int32 IceDuration)
{
	if (HexIndex < 0 || HexIndex >= HexGridData.Num()) return;

	// 1. Меняем логический тип поверхности на Лед, но НЕ ТРОГАЕМ SurfaceDuration!
	// (Таймер лужи продолжает тикать под льдом)
	HexGridData[HexIndex].SurfaceType = EHexSurfaceType::Ice;
	
	// Чтобы лед тоже когда-нибудь растаял, мы можем использовать неиспользуемую здесь переменную CloudDuration
	// Или (лучший вариант) просто сделать лед визуальной декалью/ниагарой поверх воды.
	
	// 2. Спавним плоскую Декаль льда (поверх лужи)
	if (SurfaceMaterials.Contains(EHexSurfaceType::Ice) && SurfaceMaterials[EHexSurfaceType::Ice] != nullptr)
	{
		UDecalComponent* IceDecal = NewObject<UDecalComponent>(this);
		IceDecal->SetDecalMaterial(SurfaceMaterials[EHexSurfaceType::Ice]);
		IceDecal->DecalSize = FVector(200.0f, HexSize, HexSize);
		
		// Чуть-чуть приподнимаем декаль льда (Z + 1.0f), чтобы она рисовалась поверх лужи
		FVector IceLocation = HexGridData[HexIndex].WorldLocation + FVector(0.0f, 0.0f, 1.0f);
		IceDecal->SetWorldLocationAndRotation(IceLocation, FRotator(-90.0f, 30.0f, 0.0f));
		
		IceDecal->RegisterComponent();
		IceDecal->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
		
		// Добавляем декаль в список (чтобы она удалилась, когда вода высохнет)
		SurfaceDecals.Add(HexIndex, IceDecal);
	}

	// 3. Спавним Ниагару льда (если есть)
	if (SurfaceVFX.Contains(EHexSurfaceType::Ice) && SurfaceVFX[EHexSurfaceType::Ice] != nullptr)
	{
		FVector ElevatedLocation = HexGridData[HexIndex].WorldLocation + FVector(0.0f, 0.0f, 15.0f);
		UNiagaraComponent* NiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
			SurfaceVFX[EHexSurfaceType::Ice], RootComponent, NAME_None, 
			ElevatedLocation, FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition, false
		);
		ActiveSurfaceVFX.Add(HexIndex, NiagaraComp);
	}

	// === ВАЖНЫЙ МОМЕНТ ===
	// Мы НЕ вызываем DryUpAndDestroy для лужи! 
	// Мы НЕ удаляем ActiveSurfaceActors[HexIndex].
	// Блюпринт лужи продолжает лежать на уровне, но логически на клетке теперь лед!
} 
