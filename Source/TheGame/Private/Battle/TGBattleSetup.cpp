#include "Battle/TGBattleSetup.h"
#include "TGPlayerController.h"

ATGBattleSetup::ATGBattleSetup()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

#if WITH_EDITOR
void OpenTGBattleConstructor(UTGBattleScenario* Scenario);
#endif

void ATGBattleSetup::OpenConstructor()
{
#if WITH_EDITOR
    OpenTGBattleConstructor(Scenario);
#endif
}

void ATGBattleGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    DefaultPawnClass = LoadClass<APawn>(nullptr, TEXT("/Game/Blueprints/BP_RTSCamera.BP_RTSCamera_C"));
    PlayerControllerClass = LoadClass<APlayerController>(nullptr, TEXT("/Game/Blueprints/BP_TGPlayerController.BP_TGPlayerController_C"));
    Super::InitGame(MapName, Options, ErrorMessage);
}
