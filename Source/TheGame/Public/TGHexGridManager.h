// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGHexGridManager.generated.h"
UENUM(BlueprintType)
enum class EHexSurfaceType : uint8
{
	Normal UMETA(DisplayName = "Normal"),
	Poison UMETA(DisplayName = "Poison"),
	Fire   UMETA(DisplayName = "Fire"),
	Water  UMETA(DisplayName = "Water"), // Это будет лужа воды на полу
	Ice    UMETA(DisplayName = "Ice"),
	Oil    UMETA(DisplayName = "Oil"),
	ToxicCloud UMETA(DisplayName = "Toxic Cloud"),
	PoisonOil  UMETA(DisplayName = "Poisonous Oil"),
	PoisonOil_Fire UMETA(DisplayName = "Poisonous Oil Fire"),
	PoisonOil_ToxicCloud UMETA(DisplayName = "Poisonous Toxic Cloud"),
	RainCloud UMETA(DisplayName = "Rain Cloud") 
};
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

	// Distinguishes generated obstacles from invalid terrain for constructor previews.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	bool bIsRandomObstacle = false;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	class ATGUnit* OccupyingUnit = nullptr;

	// === ДАНІ ДЛЯ РЕЛЬЄФУ ===
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	FVector SurfaceNormal = FVector::UpVector;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	TArray<FVector> CornerPoints;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	EHexSurfaceType SurfaceType = EHexSurfaceType::Normal;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 SurfaceDuration = 0; // Сколько ходов живет лужа

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<TSubclassOf<class UTGEffect>> SurfaceEffectClasses;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	class AActor* ActiveCloudActor = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 CloudDuration = 0;
	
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
	class UInstancedStaticMeshComponent* GridLinesMeshComponent;
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly, Category="Hex Grid")
	class UInstancedStaticMeshComponent* HighlightLinesComponent;
	
	void DrawHexOutline(int32 HexIndex, UInstancedStaticMeshComponent* TargetComp, float ZOffset, float Thickness);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Decals")
	class UMaterialInterface* HoverDecalMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Decals")
	class UMaterialInterface* WalkableDecalMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Decals")
	class UMaterialInterface* SpellDecalMaterial;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Decals")
	class UMaterialInterface* ObstacleDecalMaterial;
	// === МАССИВЫ АКТИВНЫХ ДЕКАЛЕЙ ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Surfaces")
	TMap<EHexSurfaceType, class UMaterialInterface*> SurfaceMaterials;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Surfaces")
	TMap<EHexSurfaceType, class UNiagaraSystem*> SurfaceVFX;

	UPROPERTY()
	TMap<int32, class UDecalComponent*> SurfaceDecals;
	
	UPROPERTY()
    TMap<int32, class UNiagaraComponent*> ActiveSurfaceVFX;

	// Функции управления поверхностями
	UFUNCTION(BlueprintCallable, Category = "Hex Grid | Surfaces")
	void SetHexSurface(int32 HexIndex, EHexSurfaceType NewSurface, int32 Duration, const TArray<TSubclassOf<class UTGEffect>>& EffectClasses);

	void UpdateSurfaces();
	UPROPERTY()
	TArray<class UDecalComponent*> ActiveHoverDecals;

	UPROPERTY()
	TArray<class UDecalComponent*> ActiveWalkableDecals;

	UPROPERTY()
	TArray<class UDecalComponent*> ActiveSpellDecals;
	
	UPROPERTY()
	TArray<class UDecalComponent*> ActiveObstacleDecals;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid | Surfaces")
	TMap<EHexSurfaceType, TSubclassOf<class AActor>> SurfaceActors;

	// Хранилище заспавненных акторов поверхностей (чтобы потом их удалить)
	UPROPERTY()
	TMap<int32, class AActor*> ActiveSurfaceActors;
	// === ФУНКЦИИ ПРОЕКЦИИ ===
	void SpawnHexDecal(int32 HexIndex, TArray<class UDecalComponent*>& DecalArray, class UMaterialInterface* DecalMat);
	UDecalComponent* CreateHexDecal(const FVector& WorldLocation, UMaterialInterface* Material);
	void ClearDecals(TArray<class UDecalComponent*>& DecalArray);
	
	//UPROPERTY(VisibleAnywhere,BlueprintReadOnly, Category="Hex Grid")
	//class UInstancedStaticMeshComponent	* ObstacleMeshComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hex Grid")
	float ObstacleChance = 0.15f;
	TSet<int32> CurrentReachableHexes;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hex Grid")
	TArray<FHexTileData> HexGridData;
	
	// UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
	// class UInstancedStaticMeshComponent* WalkableHighlightMeshComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
	class UInstancedStaticMeshComponent* PathMeshComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
	class UInstancedStaticMeshComponent* PPPPPPPPathMeshComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hex Grid")
    class UStaticMeshComponent* PathArrowComponent;
	
	UFUNCTION(BlueprintCallable, Category = "Hex Grid | Surfaces")
	void FreezeWaterToIce(int32 HexIndex, int32 IceDuration);

	// Алгоритм пошуку найкоротшого шляху A*
	UFUNCTION(BlueprintCallable, Category = "Pathfinding")
	TArray<int32> FindPath(int32 StartIndex, int32 TargetIndex);

	static int32 GetSurfaceMoveCost(EHexSurfaceType SurfaceType);
	// Returns zero for an invalid tile index.
	int32 GetTileMoveCost(int32 TileIndex) const;

	// Візуалізація шляху
	void DrawPath(const TArray<int32>& Path, int32 StartIndex);
	void ClearPath();

	// Функції для показу та приховування зони
	void ShowWalkableHexes(int32 CenterIndex, int32 Range);
	void ClearWalkableHexes();
	
	// UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	// class UInstancedStaticMeshComponent* SpellTargetMesh;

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
