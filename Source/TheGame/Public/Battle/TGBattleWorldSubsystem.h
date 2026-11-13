#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Battle/TGBattleScenario.h"
#include "TGBattleWorldSubsystem.generated.h"

class ATGHexGridManager;
class ATGUnit;

UENUM(BlueprintType)
enum class ETGBattlePreparation : uint8 { Unmanaged, WaitingForGrid, Preparing, Ready, Failed };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTGBattlePrepared, bool, bSucceeded, const TArray<FString>&, Errors);

/** Owns preparation ordering; legacy maps remain unmanaged unless a request or setup actor is present. */
UCLASS()
class THEGAME_API UTGBattleWorldSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickable() const override;

    UPROPERTY(BlueprintReadOnly, Category="Battle Constructor") ETGBattlePreparation State = ETGBattlePreparation::Unmanaged;
    UPROPERTY(BlueprintReadOnly, Category="Battle Constructor") TArray<FString> PreparationErrors;
    UPROPERTY(BlueprintReadOnly, Category="Battle Constructor") TArray<FTGBattlePlacementEntry> Deployment;
    UPROPERTY(BlueprintReadOnly, Category="Battle Constructor") TMap<FName, TObjectPtr<ATGUnit>> SpawnedSquads;
    UPROPERTY(BlueprintAssignable, Category="Battle Constructor") FTGBattlePrepared OnBattlePrepared;

    UFUNCTION(BlueprintPure, Category="Battle Constructor") bool IsManagedBattle() const { return State != ETGBattlePreparation::Unmanaged; }
    UFUNCTION(BlueprintPure, Category="Battle Constructor") bool IsBattleReady() const { return State == ETGBattlePreparation::Ready; }
    /** Call before leaving the arena; also stores the snapshot on the session subsystem. */
    UFUNCTION(BlueprintCallable, Category="Battle Constructor") TArray<FTGBattleSquadResult> CaptureResults();

    bool ProtectsHex(const ATGHexGridManager* Grid, int32 Q, int32 R) const;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient) FTGBattleRequest Request;
    float WaitingSeconds = 0.f;
    void Fail(const TArray<FString>& Errors);
    void Prepare(ATGHexGridManager* Grid);
};
