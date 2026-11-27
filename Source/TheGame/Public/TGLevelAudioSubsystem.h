#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGLevelAudioSubsystem.generated.h"

class UAudioComponent;
class UTGAudioProfile;
struct FTGAudioTrack;

UCLASS(Config=Game)
class THEGAME_API UTGLevelAudioSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    UAudioComponent* StartLoop(const FTGAudioTrack& Track, bool bPlayWhenPaused);

    UPROPERTY(Config)
    TSoftObjectPtr<UTGAudioProfile> Profile;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> MusicComponent;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> AmbienceComponent;
};
