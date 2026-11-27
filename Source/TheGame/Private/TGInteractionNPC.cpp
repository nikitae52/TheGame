#include "TGInteractionNPC.h"
#include "TGRecruiter.h"
#include "TGDialogue.h"
#include "TGQuest.h"
#include "TGExplorationCameraComponent.h"
#include "TGExplorationHUDSubsystem.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "JRPGPrototype.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "InputCoreTypes.h"

ATGInteractionNPC::ATGInteractionNPC()
{
    PrimaryActorTick.bCanEverTick=true;
    DisplayName=NSLOCTEXT("NPC","DefaultName","Співрозмовник");
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Highlight(TEXT("/Game/Prototype/Interaction/M_NPCHover.M_NPCHover"));
    HoverMaterial=Highlight.Object;
}
void ATGInteractionNPC::BeginPlay()
{
    Super::BeginPlay();
    if(auto* Body=FindComponentByClass<UCapsuleComponent>())Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    if(auto* System=GetGameInstance()->GetSubsystem<UTGQuestSubsystem>())
        for(const auto& Quest:QuestOffers)System->RegisterQuest(Quest);
}
USphereComponent* ATGInteractionNPC::GetInteractionZone() const
{
    TInlineComponentArray<USphereComponent*> Spheres(this);
    for(auto* Sphere:Spheres)if(Sphere->GetFName()==TEXT("InterractionZone"))return Sphere;
    return nullptr;
}
bool ATGInteractionNPC::IsInInteractionRange(APawn* Pawn) const
{ const auto* Zone=GetInteractionZone();return Pawn && Pawn->GetWorld()==GetWorld() && Zone && Zone->IsOverlappingActor(Pawn); }
bool ATGInteractionNPC::TryKeyboardDialogue(APlayerController* PC)
{
    if(!PC || !PC->IsLocalController() || PC->GetWorld()!=GetWorld() || !IsInInteractionRange(PC->GetPawn()) || GetWorld()->IsPaused())return false;
    const auto* Camera=PC->FindComponentByClass<UTGExplorationCameraComponent>();
    const auto* GI=GetGameInstance<UJRPGPrototypeGameInstance>();
    auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);
    if(!HUD || !HUD->bHUDShown || HUD->GetActiveMenu() || UTGQuestJournalLibrary::IsJournalOpen(PC)
        || (Camera && (Camera->bTopDownCameraEnabled || Camera->GetContextMenu() || Camera->GetDialogueCamera()))
        || (GI && GI->IsInBattle()))return false;
    return HUD->OpenDialogue(this);
}
void ATGInteractionNPC::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    // Existing recruiter Blueprint keeps its established E handler; ordinary NPCs share this one.
    if(IsA<ATGRecruiter>())return;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!PC || !PC->IsLocalController())return;
    const auto* Camera=PC->FindComponentByClass<UTGExplorationCameraComponent>();
    const auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);
    const bool bPrompt=Dialogue && HUD && HUD->bHUDShown && !HUD->GetActiveMenu()
        && !UTGQuestJournalLibrary::IsJournalOpen(PC) && (!Camera || (!Camera->bTopDownCameraEnabled && !Camera->GetDialogueCamera()))
        && IsInInteractionRange(PC->GetPawn());
    TInlineComponentArray<UWidgetComponent*> Widgets(this);
    for(auto* Widget:Widgets)if(Widget->GetFName()==TEXT("InterractionPromt"))Widget->SetVisibility(bPrompt);
    if(bPrompt && PC->WasInputKeyJustPressed(EKeys::E))TryKeyboardDialogue(PC);
}
void ATGInteractionNPC::SetInteractionHighlighted(bool bHighlighted)
{
    if(!bHighlighted)
    {
        for(const auto& Pair:PreviousOverlays)if(IsValid(Pair.Key))Pair.Key->SetOverlayMaterial(Pair.Value);
        PreviousOverlays.Empty();return;
    }
    if(!PreviousOverlays.IsEmpty() || !HoverMaterial)return;
    TInlineComponentArray<UMeshComponent*> Meshes(this);
    for(auto* Mesh:Meshes)if(Mesh->IsVisible())
    {PreviousOverlays.Add(Mesh,Mesh->GetOverlayMaterial());Mesh->SetOverlayMaterial(HoverMaterial);}
}
void ATGInteractionNPC::EndPlay(const EEndPlayReason::Type Reason)
{SetInteractionHighlighted(false);Super::EndPlay(Reason);}

ATGQuestVillager::ATGQuestVillager()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("VillagerRoot")));
    DisplayName=NSLOCTEXT("NPC","Villager","Селянин");
    Body=CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));Body->SetupAttachment(GetRootComponent());
    Body->SetCapsuleSize(32,88);Body->SetRelativeLocation(FVector(0,0,88));
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);Body->SetCanEverAffectNavigation(false);
    InterractionZone=CreateDefaultSubobject<USphereComponent>(TEXT("InterractionZone"));InterractionZone->SetupAttachment(GetRootComponent());
    InterractionZone->SetSphereRadius(120);InterractionZone->SetRelativeLocation(FVector(0,0,90));
    InterractionZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);InterractionZone->SetCollisionResponseToAllChannels(ECR_Ignore);
    InterractionZone->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);InterractionZone->SetGenerateOverlapEvents(true);InterractionZone->SetCanEverAffectNavigation(false);
    VillagerMesh=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VillagerMesh"));VillagerMesh->SetupAttachment(GetRootComponent());
    VillagerMesh->SetRelativeRotation(FRotator(0,-90,0));VillagerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);VillagerMesh->SetCanEverAffectNavigation(false);
    InterractionPromt=CreateDefaultSubobject<UWidgetComponent>(TEXT("InterractionPromt"));InterractionPromt->SetupAttachment(GetRootComponent());
    InterractionPromt->SetRelativeLocation(FVector(0,0,205));InterractionPromt->SetWidgetSpace(EWidgetSpace::Screen);InterractionPromt->SetDrawSize(FVector2D(240,50));
    InterractionPromt->SetCollisionEnabled(ECollisionEnabled::NoCollision);InterractionPromt->SetVisibility(false);
}

void ATGQuestVillager::BeginPlay()
{
    Super::BeginPlay();
    Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}
