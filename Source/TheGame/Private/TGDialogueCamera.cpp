#include "TGExplorationCameraComponent.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
float CameraPathLength(const TArray<FVector>& Path)
{
    float Length = 0;
    for (int32 I=1; I<Path.Num(); ++I) Length += FVector::Distance(Path[I-1],Path[I]);
    return Length;
}

FVector EvaluateCameraPath(const TArray<FVector>& Path, float Alpha)
{
    if (Path.IsEmpty()) return FVector::ZeroVector;
    float Remaining = CameraPathLength(Path)*Alpha;
    for (int32 I=1; I<Path.Num(); ++I)
    {
        const float Length = FVector::Distance(Path[I-1],Path[I]);
        if (Remaining <= Length && Length > UE_SMALL_NUMBER) return FMath::Lerp(Path[I-1],Path[I],Remaining/Length);
        Remaining -= Length;
    }
    return Path.Last();
}
}

bool UTGExplorationCameraComponent::DialogueSegmentClear(FVector Start, FVector End, FHitResult* OutHit) const
{
    if (!GetWorld() || Start.ContainsNaN() || End.ContainsNaN()) return false;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(DialogueCameraPath),false);
    if (DialoguePawn.IsValid()) Params.AddIgnoredActor(DialoguePawn.Get());
    if (DialogueSpeaker.IsValid()) Params.AddIgnoredActor(DialogueSpeaker.Get());
    if (DialogueCamera) Params.AddIgnoredActor(DialogueCamera);
    FHitResult Hit;
    const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_Camera,
        FCollisionShape::MakeSphere(FMath::Clamp(DialogueProbeRadius,4.f,40.f)),Params);
    if (OutHit) *OutHit = Hit;
    return !bBlocked;
}

bool UTGExplorationCameraComponent::BuildDialoguePath(FVector Start, FVector End, TArray<FVector>& OutPath) const
{
    OutPath.Reset();
    FHitResult DirectHit;
    if (DialogueSegmentClear(Start,End,&DirectHit)) { OutPath = {Start,End}; return true; }
    float Best = TNumericLimits<float>::Max();
    auto Consider = [this,&Best,&OutPath](TArray<FVector> Candidate)
    {
        const float Length = CameraPathLength(Candidate);
        if (Length >= Best) return;
        for (int32 I=1; I<Candidate.Num(); ++I)
            if (!DialogueSegmentClear(Candidate[I-1],Candidate[I])) return;
        Best = Length; OutPath = MoveTemp(Candidate);
    };
    FVector Side = FVector::CrossProduct((End-Start).GetSafeNormal(),FVector::UpVector).GetSafeNormal();
    if (Side.IsNearlyZero()) Side = FVector::RightVector;
    // Try both sides of the obstruction and routes above it. Every segment is sphere-swept.
    for (float Offset : {120.f,240.f,480.f,800.f})
        for (float Sign : {-1.f,1.f})
        {
            const FVector Shift = Side*Offset*Sign;
            Consider({Start,Start+Shift,End+Shift,End});
            Consider({Start,FMath::Lerp(Start,End,.33f)+Shift,FMath::Lerp(Start,End,.66f)+Shift,End});
        }
    float ObstacleTop = FMath::Max(Start.Z,End.Z);
    if (const auto* Obstacle = DirectHit.GetActor())
        ObstacleTop = FMath::Max(ObstacleTop,Obstacle->GetComponentsBoundingBox(true).Max.Z+DialogueProbeRadius*3);
    for (float Rise : {80.f,180.f,360.f,640.f})
    {
        const float Height = ObstacleTop+Rise;
        Consider({Start,FVector(Start.X,Start.Y,Height),FVector(End.X,End.Y,Height),End});
    }
    if (OutPath.IsEmpty()) return false;
    // Round corners only when the complete rounded path also clears the probe.
    TArray<FVector> Rounded; Rounded.Add(Start);
    for (int32 I=1; I<OutPath.Num()-1; ++I)
    {
        const FVector Corner = OutPath[I];
        const float Radius = FMath::Min(70.f,FMath::Min(FVector::Distance(OutPath[I-1],Corner),FVector::Distance(Corner,OutPath[I+1]))*.25f);
        const FVector A = Corner+(OutPath[I-1]-Corner).GetSafeNormal()*Radius;
        const FVector B = Corner+(OutPath[I+1]-Corner).GetSafeNormal()*Radius;
        Rounded.Add(A);
        for (int32 J=1; J<=6; ++J)
        {
            const float T = J/6.f;
            Rounded.Add(FMath::Square(1-T)*A+2*(1-T)*T*Corner+T*T*B);
        }
    }
    Rounded.Add(End);
    bool bRoundedClear = true;
    for (int32 I=1; I<Rounded.Num(); ++I) bRoundedClear &= DialogueSegmentClear(Rounded[I-1],Rounded[I]);
    if (bRoundedClear) OutPath = MoveTemp(Rounded);
    return true;
}

bool UTGExplorationCameraComponent::PlanDialogueFocus(FVector Start, TArray<FVector>& OutPath, FVector& OutDestination) const
{
    const auto* Speaker = DialogueSpeaker.Get(); const auto* Pawn = DialoguePawn.Get();
    if (!Speaker || !Pawn) return false;
    const FVector Focus = Speaker->GetActorLocation()+FVector(0,0,DialogueFocusHeight);
    FVector Away = (Pawn->GetActorLocation()-Speaker->GetActorLocation()).GetSafeNormal2D();
    if (Away.IsNearlyZero()) Away = -Pawn->GetActorForwardVector().GetSafeNormal2D();
    if (!bTopDownCameraEnabled) Away = Away.RotateAngleAxis(30.f,FVector::UpVector);
    const float Distance = FMath::Max(100.f,bTopDownCameraEnabled ? DialogueTopDownDistance : DialogueThirdPersonDistance);
    const float Pitch = FMath::DegreesToRadians(bTopDownCameraEnabled ? 50.f : 12.f);
    float Best = TNumericLimits<float>::Max();
    for (float Angle : {0.f,30.f,-30.f,60.f,-60.f,90.f,-90.f,180.f})
    {
        const FVector Candidate = Focus+Away.RotateAngleAxis(Angle,FVector::UpVector)*Distance*FMath::Cos(Pitch)
            +FVector(0,0,Distance*FMath::Sin(Pitch));
        // Do not finish directly behind the player's body and obscure the speaker.
        const FVector Ray = Candidate-Focus;
        const float HeroT = FVector::DotProduct((Pawn->GetActorLocation()-Focus)*FVector(1,1,0),Ray)
            /FMath::Max(1.,Ray.SizeSquared2D());
        const FVector HeroRayPoint = Focus+Ray*HeroT;
        if (HeroT>0 && HeroT<1 && FVector::DistSquared2D(Pawn->GetActorLocation(),HeroRayPoint)<FMath::Square(55.f)
            && HeroRayPoint.Z < Pawn->GetActorLocation().Z+120.f) continue;
        // The final camera must see the speaker as well as have a collision-free route.
        if (!DialogueSegmentClear(Candidate,Focus)) continue;
        TArray<FVector> Path;
        if (!BuildDialoguePath(Start,Candidate,Path)) continue;
        const float Score = CameraPathLength(Path)+FMath::Abs(Angle)*6;
        if (Score < Best) { Best = Score; OutPath = MoveTemp(Path); OutDestination = Candidate; }
    }
    return Best < TNumericLimits<float>::Max();
}

FRotator UTGExplorationCameraComponent::DialogueLookRotation(FVector Location) const
{
    const auto* Speaker = DialogueSpeaker.Get();
    if (!Speaker) return DialogueLegStart.Rotation;
    FRotator Rotation = (Speaker->GetActorLocation()+FVector(0,0,DialogueFocusHeight)-Location).Rotation();
    int32 Width=0, Height=0;
    if (auto* PC = GetPlayerController()) PC->GetViewportSize(Width,Height);
    const float Aspect = Height > 0 ? float(Width)/Height : 16.f/9.f;
    const float HalfFovTan = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(DialogueFieldOfView,20.f,100.f)*.5f));
    Rotation.Yaw -= FMath::RadiansToDegrees(FMath::Atan((2*FMath::Clamp(DialogueScreenX,.55f,.9f)-1)*HalfFovTan));
    Rotation.Pitch -= FMath::RadiansToDegrees(FMath::Atan((1-2*FMath::Clamp(DialogueScreenY,.2f,.8f))*HalfFovTan/Aspect));
    Rotation.Roll = 0;
    return Rotation;
}

bool UTGExplorationCameraComponent::BeginDialogueFocus(AActor* Speaker)
{
    auto* PC = GetPlayerController();
    if (!PC || !PC->PlayerCameraManager || !PC->GetPawn() || !IsValid(Speaker) || Speaker->GetWorld()!=GetWorld()
        || !FMath::IsFinite(DialogueBlendDuration) || !FMath::IsFinite(DialogueProbeRadius)) return false;
    StopOrbit(false);
    if (!DialogueCamera)
    {
        DialogueViewTarget = PC->GetViewTarget(); DialoguePawn = PC->GetPawn();
        DialogueLegStart = PC->PlayerCameraManager->GetCameraCacheView();
        FActorSpawnParameters Params; Params.ObjectFlags |= RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        DialogueCamera = GetWorld()->SpawnActor<ACameraActor>(DialogueLegStart.Location,DialogueLegStart.Rotation,Params);
        if (!DialogueCamera) return false;
        auto* Lens = DialogueCamera->GetCameraComponent();
        Lens->SetFieldOfView(DialogueLegStart.FOV); Lens->SetAspectRatio(DialogueLegStart.AspectRatio);
        Lens->bConstrainAspectRatio = DialogueLegStart.bConstrainAspectRatio;
        Lens->PostProcessSettings = DialogueLegStart.PostProcessSettings;
        Lens->PostProcessBlendWeight = DialogueLegStart.PostProcessBlendWeight;
        PC->SetViewTarget(DialogueCamera);
    }
    else
    {
        DialogueLegStart.Location = DialogueCamera->GetActorLocation();
        DialogueLegStart.Rotation = DialogueCamera->GetActorRotation();
        DialogueLegStart.FOV = DialogueCamera->GetCameraComponent()->FieldOfView;
    }
    DialogueSpeaker = Speaker; DialogueLastSpeakerLocation = Speaker->GetActorLocation();
    if (!PlanDialogueFocus(DialogueLegStart.Location,DialoguePath,DialogueDestination))
    {
        // An enclosed location can still turn toward the NPC without crossing geometry.
        DialogueDestination = DialogueLegStart.Location;
        DialoguePath = {DialogueDestination,DialogueDestination};
    }
    bDialogueCameraReturning = false; DialogueCameraProgress = 0; DialogueLegTime = 0;
    DialogueLegDuration = FMath::Clamp(DialogueBlendDuration,.1f,5.f);
    return true;
}

void UTGExplorationCameraComponent::EndDialogueFocus(bool bImmediate)
{
    if (!DialogueCamera) return;
    if (bImmediate) { ReleaseDialogueCamera(true); return; }
    if (bDialogueCameraReturning) return;
    auto* Source = DialogueViewTarget.Get();
    if (!Source) { ReleaseDialogueCamera(false); return; }
    FMinimalViewInfo Destination;
    Source->CalcCamera(0,Destination);
    DialogueLegStart.Location = DialogueCamera->GetActorLocation();
    DialogueLegStart.Rotation = DialogueCamera->GetActorRotation();
    DialogueLegStart.FOV = DialogueCamera->GetCameraComponent()->FieldOfView;
    if (!BuildDialoguePath(DialogueLegStart.Location,Destination.Location,DialoguePath))
    { ReleaseDialogueCamera(true); return; }
    DialogueDestination = Destination.Location;
    bDialogueCameraReturning = true; DialogueCameraProgress = 0; DialogueLegTime = 0;
    DialogueLegDuration = FMath::Clamp(DialogueReturnDuration,.1f,5.f);
}

void UTGExplorationCameraComponent::TickDialogueCamera(float DeltaTime)
{
    auto* PC = GetPlayerController();
    if (!DialogueCamera || !PC) { ReleaseDialogueCamera(false); return; }
    if (PC->GetViewTarget()!=DialogueCamera) { ReleaseDialogueCamera(false); return; }
    if (PC->GetPawn()!=DialoguePawn.Get()) { ReleaseDialogueCamera(true); return; }
    if (!bDialogueCameraReturning && !DialogueSpeaker.IsValid()) EndDialogueFocus(false);
    if (!DialogueCamera) return;
    FMinimalViewInfo ReturnView;
    if (bDialogueCameraReturning)
    {
        auto* Source = DialogueViewTarget.Get();
        if (!Source) { ReleaseDialogueCamera(false); return; }
        Source->CalcCamera(DeltaTime,ReturnView);
        if (!DialoguePath.IsEmpty()) DialoguePath.Last() = ReturnView.Location;
    }
    else if (FVector::DistSquared(DialogueSpeaker->GetActorLocation(),DialogueLastSpeakerLocation)>FMath::Square(40.f))
    {
        BeginDialogueFocus(DialogueSpeaker.Get());
    }
    DialogueLegTime += FMath::Clamp(DeltaTime,0.f,.05f);
    DialogueCameraProgress = FMath::Clamp(DialogueLegTime/DialogueLegDuration,0.f,1.f);
    const float T = DialogueCameraProgress*DialogueCameraProgress*(3-2*DialogueCameraProgress);
    const FVector Current = DialogueCamera->GetActorLocation();
    const FVector Next = EvaluateCameraPath(DialoguePath,T);
    FHitResult Hit;
    if (!DialogueSegmentClear(Current,Next,&Hit))
    {
        // A dynamic obstacle can invalidate a previously clear path. Replan from the actual camera.
        DialogueLegStart.Location = Current; DialogueLegStart.Rotation = DialogueCamera->GetActorRotation();
        DialogueLegStart.FOV = DialogueCamera->GetCameraComponent()->FieldOfView;
        const FVector Goal = bDialogueCameraReturning ? ReturnView.Location : DialogueDestination;
        if (!BuildDialoguePath(Current,Goal,DialoguePath))
        {
            if (bDialogueCameraReturning) { ReleaseDialogueCamera(true); return; }
            DialoguePath = {Current,Current};
        }
        DialogueLegDuration = FMath::Max(.2f,DialogueLegDuration*(1-DialogueCameraProgress));
        DialogueLegTime = 0; DialogueCameraProgress = 0;
        return;
    }
    const FRotator GoalRotation = bDialogueCameraReturning ? ReturnView.Rotation : DialogueLookRotation(Next);
    const FQuat Rotation = FQuat::Slerp(DialogueLegStart.Rotation.Quaternion(),GoalRotation.Quaternion(),T).GetNormalized();
    DialogueCamera->SetActorLocationAndRotation(Next,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
    DialogueCamera->GetCameraComponent()->SetFieldOfView(FMath::Lerp(DialogueLegStart.FOV,
        bDialogueCameraReturning ? ReturnView.FOV : FMath::Clamp(DialogueFieldOfView,20.f,100.f),T));
    if (bDialogueCameraReturning && DialogueCameraProgress>=1) ReleaseDialogueCamera(true);
}

void UTGExplorationCameraComponent::ReleaseDialogueCamera(bool bRestoreView)
{
    auto* PC = GetPlayerController();
    if (bRestoreView && PC && DialogueCamera && PC->GetViewTarget()==DialogueCamera)
    {
        AActor* Source = DialogueViewTarget.Get();
        if (!Source || Source->GetWorld()!=GetWorld() || PC->GetPawn()!=DialoguePawn.Get()) Source = PC->GetPawn();
        if (Source) PC->SetViewTarget(Source);
    }
    if (DialogueCamera) DialogueCamera->Destroy();
    DialogueCamera = nullptr; DialogueSpeaker.Reset(); DialogueViewTarget.Reset(); DialoguePawn.Reset();
    DialoguePath.Reset(); bDialogueCameraReturning = false; DialogueCameraProgress = 0;
}
