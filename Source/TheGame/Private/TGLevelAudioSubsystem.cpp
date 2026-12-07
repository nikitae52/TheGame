#include "TGLevelAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "JRPGPrototype.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Sound/SoundWave.h"
#include "TGAudioProfile.h"
#include "TGGameUserSettings.h"

bool UTGLevelAudioSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTGLevelAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.bAllowAudioPlayback || InWorld.GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    if (const auto* Settings = UTGGameUserSettings::Get())
    {
        Settings->ApplyMasterVolume(InWorld);
    }

    const UTGAudioProfile* Audio = Profile.LoadSynchronous();
    if (!Audio)
    {
        return;
    }

    const FString Map = UWorld::RemovePIEPrefix(InWorld.GetOutermost()->GetName());
    const AGameModeBase* GameMode = InWorld.GetAuthGameMode();
    if (Map == Audio->MenuMap.ToSoftObjectPath().GetLongPackageName())
    {
        MusicComponent = StartLoop(Audio->MainMenuMusic, true);
    }
    else if (GameMode && GameMode->IsA<ATGGameMode>())
    {
        MusicComponent = StartLoop(Audio->BattleMusic, true);
    }
    else if (Map == Audio->MountainMap.ToSoftObjectPath().GetLongPackageName())
    {
        const auto* Campaign = InWorld.GetGameInstance<UJRPGPrototypeGameInstance>();
        const bool bFinalCrystalDefeated = Campaign && Campaign->IsDefeated(Audio->FinalCrystalGuardian);
        const FTGAudioTrack& Music = bFinalCrystalDefeated && !Audio->AfterFinalCrystalMusic.Sound.IsNull()
            ? Audio->AfterFinalCrystalMusic : Audio->ExplorationMusic;
        MusicComponent = StartLoop(Music, true);
        AmbienceComponent = StartLoop(Audio->MountainAmbience, false);
    }
    else if (GameMode && GameMode->IsA<AJRPGExplorationGameMode>())
    {
        MusicComponent = StartLoop(Audio->ExplorationMusic, true);
    }
}

void UTGLevelAudioSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    for (UAudioComponent* Component : {MusicComponent.Get(), AmbienceComponent.Get()})
    {
        if (IsValid(Component))
        {
            Component->Stop();
        }
    }

    Super::OnWorldEndPlay(InWorld);
}

UAudioComponent* UTGLevelAudioSubsystem::StartLoop(const FTGAudioTrack& Track, bool bPlayWhenPaused)
{
    if (Track.Volume <= 0.f)
    {
        return nullptr;
    }

    USoundWave* Wave = Track.Sound.LoadSynchronous();
    if (!Wave)
    {
        return nullptr;
    }

    // Give each playback instance a looping wave player without editing the imported Sound Wave.
    USoundCue* Cue = NewObject<USoundCue>(this);
    USoundNodeWavePlayer* Player = NewObject<USoundNodeWavePlayer>(Cue);
    Player->SetSoundWave(Wave);
    Player->bLooping = true;
    Cue->FirstNode = Player;
    Cue->VolumeMultiplier = 1.f;
    Cue->SoundClassObject = Wave->GetSoundClass();
    Cue->CacheAggregateValues();

    UAudioComponent* Component = UGameplayStatics::CreateSound2D(this, Cue);
    if (Component)
    {
        Component->bIsUISound = bPlayWhenPaused;
        Component->FadeIn(0.65f, Track.Volume);
    }
    return Component;
}
