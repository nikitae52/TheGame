#include "TGTrainingEncounter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "JRPGPrototype.h"
#include "Styling/CoreStyle.h"
#include "TGEnemyHoverComponent.h"
#include "TGExplorationCameraComponent.h"
#include "TGHeroStateSubsystem.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    bool IsTopDown(const APlayerController* Player)
    {
        const auto* Camera = Player->FindComponentByClass<UTGExplorationCameraComponent>();
        return Camera && Camera->bTopDownCameraEnabled;
    }
}

ATGTrainingEncounter::ATGTrainingEncounter()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.1f;
    AutoPossessAI = EAutoPossessAI::Disabled;
    GetCapsuleComponent()->InitCapsuleSize(34.f, 80.f);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -80), FRotator(0, -90, 0));

    BattleTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("BattleTrigger"));
    BattleTrigger->SetupAttachment(GetCapsuleComponent());
    BattleTrigger->InitSphereRadius(115.f);
    BattleTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    BattleTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    BattleTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    BattleTrigger->SetCanEverAffectNavigation(false);

    EnemyTarget = CreateDefaultSubobject<UTGEnemyHoverComponent>(TEXT("EnemyTarget"));
    Hint = CreateDefaultSubobject<UWidgetComponent>(TEXT("TrainingHint"));
    Hint->SetupAttachment(GetCapsuleComponent());
    Hint->SetRelativeLocation(FVector(0, 0, 104));
    Hint->SetWidgetSpace(EWidgetSpace::Screen);
    Hint->SetDrawAtDesiredSize(true);
    Hint->SetPivot(FVector2D(0.5, 1));
    Hint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Hint->SetVisibility(false);
}

void ATGTrainingEncounter::BeginPlay()
{
    Super::BeginPlay();
    const auto* Campaign = GetGameInstance<UJRPGPrototypeGameInstance>();
    if (Campaign && Campaign->IsDefeated(EncounterId))
    {
        Destroy();
        return;
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        Hint->SetSlateWidget(
            SNew(SBorder)
            .Visibility(EVisibility::HitTestInvisible)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(0.03f, 0.035f, 0.05f, 0.94f))
            .Padding(FMargin(14, 8))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
                [
                    SNew(STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
                    .Justification(ETextJustify::Center)
                    .ColorAndOpacity(FLinearColor(1.f, 0.81f, 0.48f))
                    .Text(NSLOCTEXT("TrainingEncounter", "Title", "Тренувальний бій"))
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SAssignNew(HintInstructions, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
                    .Justification(ETextJustify::Center)
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
                [
                    SAssignNew(HintRecruitment, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
                    .Justification(ETextJustify::Center)
                    .ColorAndOpacity(FLinearColor(1.f, 0.81f, 0.48f))
                    .Text(NSLOCTEXT("TrainingEncounter", "Recruit", "Спершу найміть загін у таборі."))
                ]
            ]);
    }
    BattleTrigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnBattleOverlap);
}

void ATGTrainingEncounter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HintInstructions) return;

    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    APawn* Hero = Player ? Player->GetPawn() : nullptr;
    bool bShow = Hero && EnemyTarget->CanBeAttacked()
        && FVector::DistSquared(Hero->GetActorLocation(), GetActorLocation()) <= FMath::Square(1250.f);
    if (bShow)
    {
        FVector Eye;
        FRotator Rotation;
        Player->GetPlayerViewPoint(Eye, Rotation);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(TrainingHint), false, this);
        Query.AddIgnoredActor(Hero);
        bShow = !GetWorld()->LineTraceTestByChannel(Eye, GetActorLocation(), ECC_Visibility, Query);
    }
    Hint->SetVisibility(bShow);
    if (!bShow) return;

    const FText Instructions = IsTopDown(Player)
        ? NSLOCTEXT("TrainingEncounter", "TopDown", "Натисніть ПКМ на противнику\nй виберіть «Атаковать».")
        : NSLOCTEXT("TrainingEncounter", "ThirdPerson", "Підійдіть впритул до противника,\nщоб почати бій.");
    if (!Instructions.EqualTo(HintInstructions->GetText())) HintInstructions->SetText(Instructions);
    const auto* Army = UTGHeroStateLibrary::GetHeroState(this);
    HintRecruitment->SetVisibility(Army && !Army->GetArmy().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);
}

void ATGTrainingEncounter::OnBattleOverlap(UPrimitiveComponent*, AActor* OtherActor,
    UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (Player && OtherActor == Player->GetPawn() && !IsTopDown(Player))
    {
        EnemyTarget->TryStartBattle(Player);
    }
}
