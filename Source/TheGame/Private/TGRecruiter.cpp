#include "TGRecruiter.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "TGExplorationCameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ATGRecruiter::ATGRecruiter()
{
    PrimaryActorTick.bCanEverTick = true;
    FTGRecruitmentOffer Archer;Archer.UnitId=TEXT("Human_Archer");Archer.UnitPrice=40;
    FTGRecruitmentOffer Guard;Guard.UnitId=TEXT("Human_Guard");Guard.UnitPrice=60;
    FTGRecruitmentOffer Peasant;Peasant.UnitId=TEXT("Human_Peasant");Peasant.UnitPrice=25;
    Offers={Archer,Guard,Peasant};
    DisplayName=NSLOCTEXT("NPC","Recruiter","Вербувальник");
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Highlight(
        TEXT("/Game/Prototype/Interaction/M_NPCHover.M_NPCHover"));
    HoverMaterial = Highlight.Object;
}

void ATGRecruiter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    auto* PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC || !PC->IsLocalController()) return;
    const auto* Camera = PC->FindComponentByClass<UTGExplorationCameraComponent>();
    const bool bShowKeyboardPrompt = (!Camera || !Camera->bTopDownCameraEnabled)
        && bTradingEnabled && PC->GetPawn() && IsOverlappingActor(PC->GetPawn());
    TInlineComponentArray<UWidgetComponent*> Widgets(this);
    for (auto* Widget : Widgets)
        if (Widget->GetFName() == TEXT("InterractionPromt")) Widget->SetVisibility(bShowKeyboardPrompt);
}

