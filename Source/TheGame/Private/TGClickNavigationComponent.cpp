#include "TGClickNavigationComponent.h"

#include "JRPGPrototype.h"
#include "TGRecruiter.h"
#include "TGDialogue.h"
#include "TGEnemyHoverComponent.h"
#include "TGHeroStateSubsystem.h"
#include "Engine/Engine.h"
#include "TGExplorationHUDSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Layout/WidgetPath.h"
#include "InputCoreTypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SViewport.h"

UTGClickNavigationComponent::UTGClickNavigationComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    MarkerMesh = Mesh.Object;
}

APlayerController* UTGClickNavigationComponent::GetPlayerController() const
{
    return Cast<APlayerController>(GetOwner());
}

void UTGClickNavigationComponent::SetNavigationEnabled(bool bEnabled)
{
    APlayerController* PC = GetPlayerController();
    if (!PC || !PC->IsLocalController()) return;

    if (bNavigationEnabled != bEnabled)
    {
        CancelClickMovement();
        bNavigationEnabled = bEnabled;
        if (bEnabled) bWalkToDestination = false;
    }
}

bool UTGClickNavigationComponent::IsManualMovementAllowed(AController* Controller)
{
    const UTGClickNavigationComponent* Navigation = Controller ? Controller->FindComponentByClass<UTGClickNavigationComponent>() : nullptr;
    return !Navigation || (!Navigation->bNavigationEnabled && !Navigation->IsWorldInputBlocked());
}

float UTGClickNavigationComponent::ResolveMovementSpeed(AController* Controller, float ManualSpeed)
{
    const UTGClickNavigationComponent* Navigation = Controller ? Controller->FindComponentByClass<UTGClickNavigationComponent>() : nullptr;
    return Navigation && Navigation->bNavigationEnabled
        ? (Navigation->bWalkToDestination ? Navigation->WalkSpeed : Navigation->RunSpeed)
        : ManualSpeed;
}

bool UTGClickNavigationComponent::IsWorldInputBlocked() const
{
    const APlayerController* PC = GetPlayerController();
    const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
    return bUIBlocked || (LP && LP->ViewportClient && LP->ViewportClient->IgnoreInput());
}

void UTGClickNavigationComponent::SetUIBlocked(bool bBlocked)
{
    bUIBlocked = bBlocked;
    if (bBlocked) CancelClickMovement();
}

bool UTGClickNavigationComponent::EnsurePathFollowing()
{
    APlayerController* PC = GetPlayerController();
    if (!PC || !PC->GetPawn()) return false;
    if (!PathFollowing)
    {
        PathFollowing = PC->FindComponentByClass<UPathFollowingComponent>();
        if (!PathFollowing)
        {
            PathFollowing = NewObject<UPathFollowingComponent>(PC, TEXT("ExplorationPathFollowing"));
            PathFollowing->RegisterComponentWithWorld(GetWorld());
            PathFollowing->Initialize();
        }
        PathFollowing->OnRequestFinished.AddUObject(this, &UTGClickNavigationComponent::HandleMoveFinished);
        // Reject invalid/partial updated paths before the follower can advance another segment.
        PathFollowing->AddTickPrerequisiteComponent(this);
    }
    PathFollowing->UpdateCachedComponents();
    return PathFollowing->IsPathFollowingAllowed();
}

bool UTGClickNavigationComponent::IsPointerOverGameViewport() const
{
    return IsPointerOverScene(GetPlayerController());
}

bool UTGClickNavigationComponent::IsPointerOverScene(APlayerController* PC)
{
    const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
    if (!LP || !LP->ViewportClient || !FSlateApplication::IsInitialized()) return false;
    TSharedPtr<SViewport> Viewport = LP->ViewportClient->GetGameViewportWidget();
    if (!Viewport.IsValid()) return false;
    const FWidgetPath UnderPointer = FSlateApplication::Get().LocateWindowUnderMouse(
        FSlateApplication::Get().GetCursorPos(), FSlateApplication::Get().GetInteractiveTopLevelWindows());
    // UMG can be a CHILD of SViewport. Merely containing the viewport in the path
    // would also accept clicks on its UI descendants; the actual leaf must be the scene.
    return UnderPointer.IsValid() && &UnderPointer.Widgets.Last().Widget.Get() == Viewport.Get();
}

ETGClickMoveResult UTGClickNavigationComponent::TryMoveToCursor()
{
    if (!bNavigationEnabled) return Reject(ETGClickMoveResult::Disabled);
    if (IsWorldInputBlocked() || !IsPointerOverGameViewport()) return Reject(ETGClickMoveResult::UIBlocked);
    APlayerController* PC = GetPlayerController();
    ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
    if (!Hero) return Reject(ETGClickMoveResult::MovementUnavailable);

    FHitResult Hit;
    if (!PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), true, Hit))
        return Reject(ETGClickMoveResult::NoSurface);
    if (!Hero->GetCharacterMovement()->IsWalkable(Hit))
        return Reject(ETGClickMoveResult::UnwalkableSurface, &Hit.ImpactPoint);
    const bool bWalk = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
    return TryMoveToLocationWithPace(Hit.ImpactPoint, bWalk);
}

ETGClickMoveResult UTGClickNavigationComponent::TryMoveToLocation(FVector WorldLocation)
{
    return TryMoveToLocationWithPace(WorldLocation, false);
}

ETGClickMoveResult UTGClickNavigationComponent::TryMoveToLocationWithPace(FVector WorldLocation, bool bWalk)
{
    if (!bNavigationEnabled) return Reject(ETGClickMoveResult::Disabled);
    if (IsWorldInputBlocked()) return Reject(ETGClickMoveResult::UIBlocked);
    APlayerController* PC = GetPlayerController();
    APawn* Hero = PC ? PC->GetPawn() : nullptr;
    UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Hero || !Nav || WorldLocation.ContainsNaN() || !EnsurePathFollowing())
        return Reject(ETGClickMoveResult::MovementUnavailable, &WorldLocation);

    const FNavAgentProperties& Agent = Hero->GetNavAgentPropertiesRef();
    const FVector Start = Hero->GetNavAgentLocation();
    const ANavigationData* NavData = Nav->GetNavDataForProps(Agent, Start);
    FNavLocation Goal;
    if (!NavData || !Nav->ProjectPointToNavigation(WorldLocation, Goal, ProjectionExtent, NavData)
        || FVector::DistSquared2D(WorldLocation, Goal.Location) > FMath::Square(FMath::Max(ProjectionExtent.X, ProjectionExtent.Y))
        || FMath::Abs(WorldLocation.Z - Goal.Location.Z) > ProjectionExtent.Z)
        return Reject(ETGClickMoveResult::OffNavigation, &WorldLocation);

    FPathFindingQuery Query(PC, *NavData, Start, Goal.Location);
    Query.SetAllowPartialPaths(false);
    Query.SetRequireNavigableEndLocation(true);
    const FPathFindingResult Result = Nav->FindPathSync(Agent, Query);
    if (!Result.IsSuccessful() || !Result.Path.IsValid() || !Result.Path->IsValid()
        || Result.Path->IsPartial() || Result.Path->GetPathPoints().IsEmpty()
        || FVector::DistSquared2D(Result.Path->GetEndLocation(), Goal.Location) > FMath::Square(5.0))
        return Reject(ETGClickMoveResult::Unreachable, &WorldLocation);

    // Validation has no side effects on the active route. Only a valid new command replaces it.
    FAIMoveRequest Request(Goal.Location);
    Request.SetUsePathfinding(true);
    Request.SetAllowPartialPath(false);
    Request.SetRequireNavigableEndLocation(true);
    Request.SetProjectGoalLocation(false);
    Request.SetAcceptanceRadius(AcceptanceRadius);
    Request.SetReachTestIncludesAgentRadius(false);
    if (PathFollowing->HasReached(Request))
    {
        CancelClickMovement();
        bWalkToDestination = bWalk;
        CurrentDestination = Goal.Location;
        LastResult = ETGClickMoveResult::Accepted;
        return LastResult;
    }

    const FAIRequestID NewRequest = PathFollowing->RequestMove(Request, Result.Path);
    if (!NewRequest.IsValid()) return Reject(ETGClickMoveResult::MovementUnavailable, &WorldLocation);
    ActiveRequest = NewRequest;
    PendingRecruiter.Reset();
    PendingDialogueNPC.Reset();
    bPendingRecruiterDialogue = false;
    PendingEnemy.Reset();
    bWalkToDestination = bWalk;
    CurrentDestination = Goal.Location;
    bHasActiveMove = true;
    LastResult = ETGClickMoveResult::Accepted;
    ShowMarker(DestinationMarker, Goal.Location, AcceptedMarkerMaterial);
    return LastResult;
}

void UTGClickNavigationComponent::CancelClickMovement()
{
    PendingRecruiter.Reset();
    PendingDialogueNPC.Reset();
    bPendingRecruiterDialogue = false;
    PendingEnemy.Reset();
    const bool bWasMoving = bHasActiveMove;
    if (PathFollowing && bHasActiveMove)
        PathFollowing->AbortMove(*this, FPathFollowingResultFlags::ForcedScript, ActiveRequest);
    bHasActiveMove = false;
    ActiveRequest = FAIRequestID::InvalidRequest;
    if (bWasMoving)
    {
        auto* PC = GetPlayerController();
        if (auto* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr)
        {
            // Acceleration-based path following may have queued input earlier this frame.
            Hero->ConsumeMovementInputVector();
            Hero->GetCharacterMovement()->StopMovementImmediately();
        }
    }
    if (IsValid(DestinationMarker)) DestinationMarker->SetActorHiddenInGame(true);
}

void UTGClickNavigationComponent::StopCurrentAction()
{
    if (!bNavigationEnabled || IsWorldInputBlocked()) return;
    CancelClickMovement();
    if (auto* PC = GetPlayerController())
    {
        PC->StopMovement();
        if (auto* Hero = Cast<ACharacter>(PC->GetPawn()))
        {
            Hero->ConsumeMovementInputVector();
            Hero->GetCharacterMovement()->StopMovementImmediately();
        }
    }
    if (IsValid(RejectionMarker)) RejectionMarker->SetActorHiddenInGame(true);
}

bool UTGClickNavigationComponent::TryInteractWithRecruiter(ATGRecruiter* Recruiter)
{
    return TryApproachRecruiter(Recruiter, false);
}

bool UTGClickNavigationComponent::TryTalkToRecruiter(ATGRecruiter* Recruiter)
{
    return TryApproachRecruiter(Recruiter, true);
}

bool UTGClickNavigationComponent::TryTalkToNPC(ATGInteractionNPC* NPC) { return TryApproachRecruiter(NPC,true); }

bool UTGClickNavigationComponent::TryApproachRecruiter(ATGInteractionNPC* Recruiter, bool bDialogue)
{
    auto* PC = GetPlayerController();
    APawn* Hero = PC ? PC->GetPawn() : nullptr;
    if (!bNavigationEnabled || IsWorldInputBlocked() || !Hero || !IsValid(Recruiter)
        || Recruiter->GetWorld() != GetWorld() || (!bDialogue && (!Cast<ATGRecruiter>(Recruiter) || !Cast<ATGRecruiter>(Recruiter)->bTradingEnabled))) return false;
    FString Error;
    if (bDialogue && (!Recruiter->Dialogue || !Recruiter->DialogueWidgetClass
        || !Recruiter->Dialogue->ValidateDialogue(Error))) return false;
    if (Recruiter->IsInInteractionRange(Hero))
    {
        StopCurrentAction();
        if (auto* HUD = UTGExplorationHUDLibrary::GetPresenter(PC))
            return bDialogue ? HUD->OpenDialogue(Recruiter) : HUD->OpenRecruitment(Recruiter);
        return false;
    }
    const auto* Zone = Recruiter->GetInteractionZone();
    if (!Zone) return false;
    const FVector Center = Zone->GetComponentLocation();
    // Stay comfortably inside the overlap, outside the NPC body, and use only complete paths.
    const float Radius = Zone->GetScaledSphereRadius() * 0.7f;
    TArray<FVector> Candidates;
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const float Angle = 2 * PI * Index / 16;
        Candidates.Add(FVector(Center.X + Radius * FMath::Cos(Angle),
            Center.Y + Radius * FMath::Sin(Angle), Recruiter->GetActorLocation().Z));
    }
    Candidates.Sort([Hero](const FVector& A, const FVector& B)
        { return FVector::DistSquared2D(Hero->GetActorLocation(), A) < FVector::DistSquared2D(Hero->GetActorLocation(), B); });
    for (const FVector& Candidate : Candidates)
    {
        if (TryMoveToLocation(Candidate) == ETGClickMoveResult::Accepted && bHasActiveMove)
        {
            PendingRecruiter = Cast<ATGRecruiter>(Recruiter);
            PendingDialogueNPC = bDialogue ? Recruiter : nullptr;
            bPendingRecruiterDialogue = bDialogue;
            return true;
        }
    }
    return false;
}

bool UTGClickNavigationComponent::TryAttackEnemy(AActor* Enemy)
{
    auto* PC = GetPlayerController();
    APawn* Hero = PC ? PC->GetPawn() : nullptr;
    auto* Target = IsValid(Enemy) ? Enemy->FindComponentByClass<UTGEnemyHoverComponent>() : nullptr;
    if (!bNavigationEnabled || IsWorldInputBlocked() || !Hero || !Target
        || Enemy->GetWorld() != GetWorld() || !Target->CanBeAttacked()) return false;
    const auto* State = UTGHeroStateLibrary::GetHeroState(this);
    if (!State || State->GetArmy().IsEmpty())
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(0x54474152, 5.f, FColor::Orange,
            NSLOCTEXT("Encounter", "RecruitBeforeAttack", "Щоб напасти, потрібен хоча б один загін. Найміть війська у вербувальника.").ToString());
        return false;
    }
    auto* Zone = Target->GetBattleTrigger();
    if (Zone->IsOverlappingActor(Hero))
    {
        StopCurrentAction();
        return Target->TryStartBattle(PC);
    }

    const FVector Center = Zone->GetComponentLocation();
    const auto* EnemyPawn = Cast<APawn>(Enemy);
    const double GroundZ = EnemyPawn ? EnemyPawn->GetNavAgentLocation().Z : Enemy->GetActorLocation().Z;
    const float Radius = Zone->GetScaledSphereRadius() * 0.7f;
    TArray<FVector> Candidates;
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const float Angle = 2 * PI * Index / 16;
        Candidates.Add(FVector(Center.X + Radius * FMath::Cos(Angle),
            Center.Y + Radius * FMath::Sin(Angle), GroundZ));
    }
    Candidates.Sort([Hero](const FVector& A, const FVector& B)
        { return FVector::DistSquared2D(Hero->GetActorLocation(), A) < FVector::DistSquared2D(Hero->GetActorLocation(), B); });
    for (const FVector& Candidate : Candidates)
        if (TryMoveToLocation(Candidate) == ETGClickMoveResult::Accepted && bHasActiveMove)
        {
            PendingEnemy = Enemy;
            LastAttackTargetLocation = Enemy->GetActorLocation();
            NextAttackRepathTime = GetWorld()->GetTimeSeconds() + 0.35;
            if (IsValid(RejectionMarker)) RejectionMarker->SetActorHiddenInGame(true);
            return true;
        }
    return false;
}

void UTGClickNavigationComponent::HandleMoveFinished(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
    if (RequestID != ActiveRequest) return;
    bHasActiveMove = false;
    ActiveRequest = FAIRequestID::InvalidRequest;
    if (IsValid(DestinationMarker)) DestinationMarker->SetActorHiddenInGame(true);
}

void UTGClickNavigationComponent::ShowMarker(TObjectPtr<AStaticMeshActor>& Marker, const FVector& Location, UMaterialInterface* Material)
{
    if (!MarkerMesh || !Material || !GetWorld()) return;
    if (!IsValid(Marker))
    {
        FActorSpawnParameters Params;
        Params.Owner = GetOwner();
        Params.ObjectFlags |= RF_Transient;
        Marker = GetWorld()->SpawnActor<AStaticMeshActor>(Params);
        if (!Marker) return;
        UStaticMeshComponent* Mesh = Marker->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(MarkerMesh);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Marker->SetActorScale3D(FVector(0.65, 0.65, 0.025));
    }
    Marker->GetStaticMeshComponent()->SetMaterial(0, Material);
    Marker->SetActorLocation(Location + FVector(0, 0, 3.0));
    Marker->SetActorHiddenInGame(false);
}

ETGClickMoveResult UTGClickNavigationComponent::Reject(ETGClickMoveResult Reason, const FVector* Location)
{
    LastResult = Reason;
    if (Location && !Location->ContainsNaN())
    {
        ShowMarker(RejectionMarker, *Location, RejectedMarkerMaterial);
        RejectionExpiry = GetWorld()->GetTimeSeconds() + 0.9;
    }
    return LastResult;
}

void UTGClickNavigationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (IsValid(RejectionMarker) && GetWorld()->GetTimeSeconds() >= RejectionExpiry)
        RejectionMarker->SetActorHiddenInGame(true);
    if (PendingEnemy.IsStale() || PendingRecruiter.IsStale() || PendingDialogueNPC.IsStale()) CancelClickMovement();
    if (PendingEnemy.IsValid())
    {
        AActor* Enemy = PendingEnemy.Get();
        auto* Target = Enemy->FindComponentByClass<UTGEnemyHoverComponent>();
        auto* PC = GetPlayerController();
        if (!bNavigationEnabled || IsWorldInputBlocked() || !PC || !PC->GetPawn()
            || !Target || !Target->CanBeAttacked())
            CancelClickMovement();
        else if (Target->GetBattleTrigger()->IsOverlappingActor(PC->GetPawn()))
        {
            StopCurrentAction();
            Target->TryStartBattle(PC);
        }
        else if (GetWorld()->GetTimeSeconds() >= NextAttackRepathTime
            && (!bHasActiveMove || FVector::DistSquared2D(LastAttackTargetLocation, Enemy->GetActorLocation()) > FMath::Square(60.0)))
        {
            // Validate a new complete path when the selected enemy changes position.
            if (!TryAttackEnemy(Enemy)) CancelClickMovement();
        }
    }
    if (PendingRecruiter.IsValid() || PendingDialogueNPC.IsValid())
    {
        ATGInteractionNPC* Recruiter = PendingDialogueNPC.IsValid() ? PendingDialogueNPC.Get() : PendingRecruiter.Get();
        const auto* Trader=Cast<ATGRecruiter>(Recruiter);
        auto* PC = GetPlayerController();
        if (!bNavigationEnabled || IsWorldInputBlocked() || (!bPendingRecruiterDialogue && (!Trader || !Trader->bTradingEnabled)) || !PC || !PC->GetPawn())
            CancelClickMovement();
        else if (Recruiter->IsInInteractionRange(PC->GetPawn()))
        {
            const bool bDialogue = bPendingRecruiterDialogue;
            StopCurrentAction();
            if (auto* HUD = UTGExplorationHUDLibrary::GetPresenter(PC))
            {
                if (bDialogue) HUD->OpenDialogue(Recruiter);
                else HUD->OpenRecruitment(Recruiter);
            }
        }
        else if (!bHasActiveMove) { PendingRecruiter.Reset(); PendingDialogueNPC.Reset(); bPendingRecruiterDialogue = false; }
    }
    if (!bHasActiveMove) return;
    const UJRPGPrototypeGameInstance* GI = GetWorld()->GetGameInstance<UJRPGPrototypeGameInstance>();
    const FNavPathSharedPtr Path = PathFollowing ? PathFollowing->GetPath() : nullptr;
    if (!bNavigationEnabled || IsWorldInputBlocked() || (GI && GI->IsInBattle()) || !Path.IsValid()
        || !Path->IsValid() || Path->IsPartial())
        CancelClickMovement();
}

void UTGClickNavigationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CancelClickMovement();
    if (PathFollowing) PathFollowing->OnRequestFinished.RemoveAll(this);
    if (IsValid(DestinationMarker)) DestinationMarker->Destroy();
    if (IsValid(RejectionMarker)) RejectionMarker->Destroy();
    Super::EndPlay(EndPlayReason);
}
