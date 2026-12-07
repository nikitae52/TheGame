#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TGAudioProfile.generated.h"

class USoundWave;
class UWorld;

USTRUCT(BlueprintType)
struct FTGAudioTrack
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio")
    TSoftObjectPtr<USoundWave> Sound;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio", meta=(ClampMin="0.0", ClampMax="1.0"))
    float Volume = 0.5f;
};

UCLASS(BlueprintType)
class THEGAME_API UTGAudioProfile : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
    FTGAudioTrack MainMenuMusic;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
    FTGAudioTrack ExplorationMusic;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
    FTGAudioTrack BattleMusic;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music")
    FTGAudioTrack AfterFinalCrystalMusic;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience")
    FTGAudioTrack MountainAmbience;

    UPROPERTY(EditAnywhere, Category="Routing")
    TSoftObjectPtr<UWorld> MenuMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Intro/L_MainMenu.L_MainMenu")));

    UPROPERTY(EditAnywhere, Category="Routing")
    TSoftObjectPtr<UWorld> MountainMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Prototype/MountainTraverse/Maps/L_MountainTraverse_Blockout.L_MountainTraverse_Blockout")));

    UPROPERTY(EditAnywhere, Category="Routing")
    FName FinalCrystalGuardian = TEXT("MT_Patrol_C");
};
