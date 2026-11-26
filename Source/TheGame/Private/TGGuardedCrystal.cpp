#include "TGGuardedCrystal.h"
#include "JRPGPrototype.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Light.h"
#include "GameFramework/PlayerController.h"

ATGGuardedCrystal::ATGGuardedCrystal()
{
    PrimaryActorTick.bCanEverTick=true;
    Rubble=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rubble"));
    Rubble->SetupAttachment(GetRootComponent());
    Rubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rubble->SetCanEverAffectNavigation(false);
    Rubble->SetVisibility(false);
    CrystalGrowths=CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("CrystalGrowths"));
    CrystalGrowthRubble=CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("CrystalGrowthRubble"));
    for(auto* Group : {CrystalGrowths.Get(), CrystalGrowthRubble.Get()})
    {
        Group->SetupAttachment(GetRootComponent());
        Group->SetAbsolute(false,false,true);
        Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Group->SetCanEverAffectNavigation(false);
        Group->SetGenerateOverlapEvents(false);
        Group->SetCastShadow(false);
        Group->SetAffectDistanceFieldLighting(false);
    }
    CrystalGrowths->SetCullDistances(9500,11500);
    CrystalGrowthRubble->SetCullDistances(5000,7000);
    CrystalGrowthRubble->SetVisibility(false);
    Hint=CreateDefaultSubobject<UWidgetComponent>(TEXT("CrystalHint"));
    Hint->SetupAttachment(GetRootComponent());
    Hint->SetAbsolute(false,false,true);
    Hint->SetWidgetSpace(EWidgetSpace::Screen);
    Hint->SetDrawSize(FVector2D(340,62));
    Hint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Hint->SetVisibility(false);
}

void ATGGuardedCrystal::BeginPlay()
{
    Super::BeginPlay();
    auto* Campaign=GetGameInstance<UJRPGPrototypeGameInstance>();
    if(Campaign && Campaign->IsDefeated(GuardianId))
    {
        bAwaitingBreak=Campaign->ConsumeCrystalBreak(GuardianId);
        if(!bAwaitingBreak) Shatter(false);
    }
    if(!bShattered && !bAwaitingBreak) SetActorTickInterval(.12f);
}

void ATGGuardedCrystal::Shatter(bool bAnimate)
{
    bAwaitingBreak=false;
    bShattered=true;
    BreakTime=0;
    GetStaticMeshComponent()->SetVisibility(false);
    GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Hint->SetVisibility(false);
    Rubble->SetVisibility(true);
    CrystalGrowths->SetVisibility(false);
    CrystalGrowthRubble->SetVisibility(true);
    if(GlowLight) GlowLight->GetLightComponent()->SetVisibility(false);
    if(bAnimate && FragmentMesh)
    {
        LaunchGrowthChips();
        for(int32 I=0; I<14; ++I)
        {
            auto* Chip=NewObject<UStaticMeshComponent>(this);
            Chip->SetMobility(EComponentMobility::Movable);
            Chip->SetStaticMesh(FragmentMesh);
            Chip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Chip->SetCanEverAffectNavigation(false);
            Chip->SetupAttachment(GetRootComponent());
            Chip->RegisterComponent();
            Fragments.Add(Chip);
        }
    }
    SetActorTickEnabled(!Fragments.IsEmpty());
}

void ATGGuardedCrystal::LaunchGrowthChips()
{
    const APlayerController* PC=GetWorld()->GetFirstPlayerController();
    const APawn* Pawn=PC ? PC->GetPawn() : nullptr;
    const FVector ViewOrigin=Pawn ? Pawn->GetActorLocation() : GetActorLocation();
    TArray<TPair<double, FTransform>> NearbyGrowths;
    for(int32 Index=0; Index<CrystalGrowths->GetInstanceCount(); ++Index)
    {
        FTransform Growth;
        if(!CrystalGrowths->GetInstanceTransform(Index,Growth,true)) continue;
        const double Distance=FVector::DistSquared(ViewOrigin,Growth.GetLocation());
        if(Distance<=FMath::Square(4300.0)) NearbyGrowths.Emplace(Distance,Growth);
    }
    if(NearbyGrowths.IsEmpty()) return;
    NearbyGrowths.Sort([](const auto& A, const auto& B) { return A.Key<B.Key; });
    constexpr int32 MaxAnimatedGrowths=24;
    for(int32 Index=0; Index<FMath::Min(MaxAnimatedGrowths,NearbyGrowths.Num()); ++Index)
    {
        const FTransform& Growth=NearbyGrowths[Index].Value;
        GrowthChipLaunches.Emplace(Growth.GetRotation(),Growth.TransformPosition(FVector(-20,0,95)),FVector(.29));
        GrowthChipLaunches.Emplace(Growth.GetRotation(),Growth.TransformPosition(FVector(20,0,175)),FVector(.22));
    }
    GrowthChips=NewObject<UInstancedStaticMeshComponent>(this);
    GrowthChips->SetupAttachment(GetRootComponent());
    GrowthChips->SetAbsolute(false,false,true);
    GrowthChips->SetMobility(EComponentMobility::Movable);
    GrowthChips->SetStaticMesh(FragmentMesh);
    GrowthChips->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GrowthChips->SetCanEverAffectNavigation(false);
    GrowthChips->SetCastShadow(false);
    GrowthChips->RegisterComponent();
    GrowthChips->AddInstances(GrowthChipLaunches,false,true,false);
}

void ATGGuardedCrystal::UpdateGrowthChips(float Time)
{
    if(!GrowthChips) return;
    TArray<FTransform> Transforms;
    Transforms.Reserve(GrowthChipLaunches.Num());
    const FQuat Spin=FRotator(155*Time,65*Time,110*Time).Quaternion();
    const float Fade=FMath::Clamp((1.0f-Time)*2.5f,0.f,1.f);
    for(int32 Index=0; Index<GrowthChipLaunches.Num(); ++Index)
    {
        const FTransform& Launch=GrowthChipLaunches[Index];
        const float Angle=Index*2.39996f;
        const float Radius=(65+12*(Index%4))*Time;
        const FVector Offset(FMath::Cos(Angle)*Radius,FMath::Sin(Angle)*Radius,90*Time-240*Time*Time);
        Transforms.Emplace(Spin*Launch.GetRotation(),Launch.GetLocation()+Offset,Launch.GetScale3D()*Fade);
    }
    GrowthChips->BatchUpdateInstancesTransforms(0,Transforms,true,true,true);
}

void ATGGuardedCrystal::UpdateHint()
{
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    APawn* Pawn=PC ? PC->GetPawn() : nullptr;
    const FVector Base=GetActorLocation();
    bool bShow=Pawn && FVector::DistSquared(Pawn->GetActorLocation(),Base)<=FMath::Square(HintDistance);
    if(bShow)
    {
        FVector Eye;
        FRotator Rotation;
        PC->GetPlayerViewPoint(Eye,Rotation);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CrystalHint),false,this);
        Query.AddIgnoredActor(Pawn);
        const FVector Aim=Base+FVector(0,0,180);
        bShow=!GetWorld()->LineTraceTestByChannel(Eye,Aim,ECC_Visibility,Query);
        if(bShow)
        {
            FVector Anchor=Base;
            Anchor.Z=GetStaticMeshComponent()->Bounds.GetBox().Max.Z+35;
            // Keep the caption on the visible part of a tall crystal at close range.
            int32 Width,Height;
            PC->GetViewportSize(Width,Height);
            FVector2D Pixel;
            while(Anchor.Z>Aim.Z && (!PC->ProjectWorldLocationToScreen(Anchor,Pixel,true) || Pixel.Y<52))
                Anchor.Z=FMath::Max(Aim.Z,Anchor.Z-80.);
            Hint->SetWorldLocation(Anchor);
        }
    }
    Hint->SetVisibility(bShow);
}

void ATGGuardedCrystal::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(bAwaitingBreak)
    {
        BreakTime+=DeltaSeconds;
        if(BreakTime>=.95f) Shatter(true);
        return;
    }
    if(!bShattered) { UpdateHint(); return; }
    BreakTime+=DeltaSeconds;
    const float T=BreakTime;
    if(GrowthChips && T>=1.f)
    {
        GrowthChips->DestroyComponent();
        GrowthChips=nullptr;
        GrowthChipLaunches.Reset();
    }
    UpdateGrowthChips(T);
    for(int32 I=0; I<Fragments.Num(); ++I)
    {
        const float Angle=I*2.39996f;
        const float Radius=12+(65+8*(I%5))*T;
        const float Z=FMath::Max(4.f,45+19*(I%13)+(35+13*(I%4))*T-215*T*T);
        UStaticMeshComponent* Chip=Fragments[I];
        Chip->SetRelativeLocationAndRotation(FVector(FMath::Cos(Angle)*Radius,FMath::Sin(Angle)*Radius,Z),
            FRotator(I*31+T*145,I*73+T*60,I*19+T*95));
        Chip->SetRelativeScale3D(FVector((.65f+.11f*(I%6))*FMath::Clamp((1.65f-T)*2.5f,0.f,1.f)));
    }
    if(T>=1.65f)
    {
        for(UStaticMeshComponent* Chip:Fragments) Chip->DestroyComponent();
        Fragments.Reset();
        SetActorTickEnabled(false);
    }
}
