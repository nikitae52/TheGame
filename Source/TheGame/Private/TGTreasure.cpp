#include "TGTreasure.h"

#include "TGHeroStateSubsystem.h"
#include "JRPGPrototype.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

ATGBuriedTreasure::ATGBuriedTreasure()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("TreasureRoot")));
    Signal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Signal"));
    Signal->SetupAttachment(RootComponent);
    Excavation = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Excavation"));
    Excavation->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    Signal->SetStaticMesh(Sphere.Object);
    Signal->SetRelativeLocation(FVector(0,0,35)); Signal->SetRelativeScale3D(FVector(.14f));
    Excavation->SetStaticMesh(Cylinder.Object);
    Excavation->SetRelativeLocation(FVector(0,0,1)); Excavation->SetRelativeScale3D(FVector(1,1,.015f));
    for (auto* Mesh : {Signal.Get(), Excavation.Get()})
    {
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false); Mesh->SetCastShadow(false);
    }
    // Visible in the editor for placement; BeginPlay hides both until discovery / excavation.
}

void ATGBuriedTreasure::BeginPlay()
{
    Super::BeginPlay();
    if (SignalMaterial) Signal->SetMaterial(0,SignalMaterial);
    if (ExcavationMaterial) Excavation->SetMaterial(0,ExcavationMaterial);
    UpdatePresentation(false);
}

FString ATGBuriedTreasure::GetTreasureKey() const
{
    if (!GetWorld() || TreasureId.IsNone()) return FString();
    return UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) + TEXT(":") + TreasureId.ToString();
}

bool ATGBuriedTreasure::IsCollected() const
{
    const auto* State = UTGHeroStateLibrary::GetHeroState(this);
    return State && State->HasCollectedTreasure(GetTreasureKey());
}

bool ATGBuriedTreasure::IsIdentityUnique() const
{
    if (!GetWorld() || TreasureId.IsNone()) return false;
    for (TActorIterator<ATGBuriedTreasure> It(GetWorld()); It; ++It)
        if (*It != this && It->TreasureId == TreasureId) return false;
    return true;
}

bool ATGBuriedTreasure::CanBeDetectedBy(APlayerController* Player) const
{
    const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    const auto* State = UTGHeroStateLibrary::GetHeroState(this);
    const auto* GI = GetWorld() ? GetWorld()->GetGameInstance<UJRPGPrototypeGameInstance>() : nullptr;
    if (!bEnabled || GoldAmount <= 0 || !Pawn || Player->GetWorld() != GetWorld()
        || !Player->IsLocalController() || !State || State->IsArmyBattleLocked()
        || (GI && GI->IsInBattle()) || IsCollected() || !IsIdentityUnique()
        || !FMath::IsFinite(DetectionRadius) || !FMath::IsFinite(DigRadius)
        || !FMath::IsFinite(MaxHeightDifference) || DetectionRadius <= 0 || DigRadius <= 0 || MaxHeightDifference < 0)
        return false;
    FVector Feet = Pawn->GetActorLocation();
    if (const auto* Character = Cast<ACharacter>(Pawn)) Feet.Z -= Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (FVector::DistSquared2D(Feet,GetActorLocation()) > FMath::Square(FMath::Max(DetectionRadius,DigRadius))
        || FMath::Abs(Feet.Z-GetActorLocation().Z) > MaxHeightDifference) return false;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TreasureVisibility),false,Pawn);
    Params.AddIgnoredActor(this);
    FHitResult Hit;
    return !GetWorld()->LineTraceSingleByChannel(Hit,Pawn->GetActorLocation()+FVector(0,0,20),
        GetActorLocation()+FVector(0,0,30),ECC_Visibility,Params);
}

bool ATGBuriedTreasure::CanBeDugBy(APlayerController* Player) const
{
    return CanBeDetectedBy(Player)
        && FVector::DistSquared2D(Player->GetPawn()->GetActorLocation(),GetActorLocation()) <= FMath::Square(DigRadius);
}

bool ATGBuriedTreasure::TryCollect(APlayerController* Player)
{
    if (!CanBeDugBy(Player)) return false;
    auto* State = UTGHeroStateLibrary::GetHeroState(this);
    if (!State || !State->TryCollectTreasure(GetTreasureKey(),GoldAmount)) return false;
    UpdatePresentation(false);
    return true;
}

void ATGBuriedTreasure::UpdatePresentation(bool bDetected)
{
    const bool bCollected = IsCollected();
    bSignalVisible = bDetected && !bCollected;
    Signal->SetVisibility(bSignalVisible);
    Excavation->SetVisibility(bCollected);
    SetActorTickEnabled(bSignalVisible);
}

void ATGBuriedTreasure::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Wave = FMath::Sin(GetWorld()->GetTimeSeconds()*3.5f);
    Signal->SetRelativeLocation(FVector(0,0,35+Wave*9));
    Signal->SetRelativeScale3D(FVector(.12f+Wave*.025f));
}

void UTGTreasureFoundWidget::SetGoldReward(int64 Gold)
{
    GoldReward = Gold;
    if (Text_Reward) Text_Reward->SetText(FText::Format(
        NSLOCTEXT("Treasure","GoldReward","Знайдено золота: {0}"),FText::AsNumber(Gold)));
}
