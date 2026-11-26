#include "TGEnemyHoverComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "JRPGPrototype.h"
#include "UObject/UnrealType.h"

USphereComponent* UTGEnemyHoverComponent::GetBattleTrigger() const
{
    TInlineComponentArray<USphereComponent*> Spheres(GetOwner());
    for (auto* Sphere : Spheres)
        if (Sphere->GetFName() == TEXT("BattleTrigger")) return Sphere;
    return nullptr;
}

FName UTGEnemyHoverComponent::GetEncounterId() const
{
    const auto* Property = FindFProperty<FNameProperty>(GetOwner()->GetClass(), TEXT("EncounterId"));
    return Property ? Property->GetPropertyValue_InContainer(GetOwner()) : NAME_None;
}

bool UTGEnemyHoverComponent::CanBeAttacked() const
{
    const auto* Trigger = GetBattleTrigger();
    const auto* GI = GetWorld() ? GetWorld()->GetGameInstance<UJRPGPrototypeGameInstance>() : nullptr;
    const FName Id = GetEncounterId();
    return IsValid(GetOwner()) && !GetOwner()->IsActorBeingDestroyed() && !GetOwner()->IsHidden()
        && Trigger && Trigger->GetGenerateOverlapEvents() && Trigger->IsQueryCollisionEnabled()
        && Trigger->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap
        && GI && !GI->IsInBattle() && !Id.IsNone() && !GI->IsDefeated(Id);
}

bool UTGEnemyHoverComponent::TryStartBattle(APlayerController* PC)
{
    if (!CanBeAttacked() || !PC || PC->GetWorld() != GetWorld() || !PC->GetPawn()
        || !GetBattleTrigger()->IsOverlappingActor(PC->GetPawn())) return false;
    auto* Campaign = GetWorld()->GetGameInstance<UJRPGPrototypeGameInstance>();
    return BattleScenario
        ? Campaign->BeginEncounterWithScenario(GetEncounterId(), PC->GetPawn(), BattleScenario)
        : Campaign->BeginEncounter(GetEncounterId(), PC->GetPawn());
}

void UTGEnemyHoverComponent::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Capsule = GetOwner()->FindComponentByClass<UCapsuleComponent>())
    {
        CursorCapsule = Capsule;
        PreviousVisibilityResponse = Capsule->GetCollisionResponseToChannel(ECC_Visibility);
        Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    }
}

void UTGEnemyHoverComponent::SetHighlighted(bool bEnabled)
{
    if (bHighlighted == bEnabled) return;
    bHighlighted = bEnabled;
    if (!bEnabled)
    {
        for (const auto& Entry : PreviousDepthState)
            if (IsValid(Entry.Key))
            {
                Entry.Key->SetCustomDepthStencilValue(Entry.Value & 255);
                Entry.Key->SetRenderCustomDepth((Entry.Value & 256) != 0);
            }
        PreviousDepthState.Empty();
        return;
    }
    TInlineComponentArray<UMeshComponent*> Meshes(GetOwner());
    for (auto* Mesh : Meshes)
    {
        if (!Mesh->IsVisible() || Mesh->bHiddenInGame) continue;
        PreviousDepthState.Add(Mesh, Mesh->CustomDepthStencilValue | (Mesh->bRenderCustomDepth ? 256 : 0));
        Mesh->SetCustomDepthStencilValue(HoverStencil);
        Mesh->SetRenderCustomDepth(true);
    }
}

void UTGEnemyHoverComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    SetHighlighted(false);
    if (CursorCapsule.IsValid()) CursorCapsule->SetCollisionResponseToChannel(ECC_Visibility, PreviousVisibilityResponse);
    Super::EndPlay(Reason);
}
