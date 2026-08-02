// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGHexGridManager.generated.h"

USTRUCT(BlueprintType)
struct FHexTileData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	int32 Q=0;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	int32 R=0;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	bool bIsWalkable = true;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	class ATGUnit* OccupyingUnit = nullptr;
};
UCLASS()
class THEGAME_API ATGHexGridManager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ATGHexGridManager();
	
	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	//virtual void Tick(float DeltaTime) override;
	UPROPERTY(EditAnywhere,BlueprintReadWrite, Category="Hex Grid")
	int32 GridWidth = 10;
	UPROPERTY(EditAnywhere,BlueprintReadWrite, Category="Hex Grid")
	int32 GridHeight = 10;
	UPROPERTY(EditAnywhere,BlueprintReadWrite, Category="Hex Grid")
	float HexSize = 100.0f;
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly, Category="Hex Grid")
	class UInstancedStaticMeshComponent* HexMeshComponent;
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly, Category="Hex Grid")
	class UStaticMeshComponent* HighlightMeshComponent;
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly, Category="Hex Grid")
	class UInstancedStaticMeshComponent	* ObstacleMeshComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid")
	float ObstacleChance = 0.15f;
	TSet<int32> CurrentReachableHexes;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hex Grid")
	TArray<FHexTileData> HexGridData;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
	class UInstancedStaticMeshComponent* WalkableHighlightMeshComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
	class UInstancedStaticMeshComponent* PathMeshComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
	class UInstancedStaticMeshComponent* PPPPPPPPathMeshComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
    class UStaticMeshComponent* PathArrowComponent;

	// Алгоритм пошуку найкоротшого шляху A*
	UFUNCTION(BlueprintCallable, Category = "Pathfinding")
	TArray<int32> FindPath(int32 StartIndex, int32 TargetIndex);

	// Візуалізація шляху
	void DrawPath(const TArray<int32>& Path, int32 StartIndex);
	void ClearPath();

	// Функції для показу та приховування зони
	void ShowWalkableHexes(int32 CenterIndex, int32 Range);
	void ClearWalkableHexes();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UInstancedStaticMeshComponent* SpellTargetMesh;

	// Функции управления магической подсветкой
	void HighlightSpellTargets(const TArray<int32>& TargetIndices);
	void ClearSpellTargets();
	
	
	void HighlightHex(int32 Index);
	
	UFUNCTION(BlueprintCallable, Category = "Hex Grid")
	int32 GetTileIndexByCoords(int32 Q, int32 R);
	
	UFUNCTION(BlueprintCallable, Category="Hex Grid")
	void GenerateGrid();
	UFUNCTION(BlueprintCallable, Category = "Hex Grid")
	int32 GetHexDistance(int32 IndexA, int32 IndexB);
private:
	FVector GetHexCorner(const FVector& Center, float Size, int32 CornerIndex);
};
