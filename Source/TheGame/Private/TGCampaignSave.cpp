#include "TGCampaignSave.h"
#include "TGSaveMenu.h"
#include "JRPGPrototype.h"
#include "TGExplorationHUDSubsystem.h"
#include "TGExplorationCameraComponent.h"
#include "TGClickNavigationComponent.h"
#include "TGEnemyHoverComponent.h"
#include "QuestJournal/TGQuestJournalPresenter.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SphereComponent.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Misc/Crc.h"
#include "Misc/ConfigCacheIni.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "UObject/UnrealType.h"

namespace
{
    constexpr uint32 SaveMagic=0x56475354,EnvelopeVersion=1;
    constexpr int32 CampaignSaveHeaderBytes=16,MaxPayload=8*1024*1024;
    FText Unavailable(){return NSLOCTEXT("Save","Unavailable","Зараз ця дія недоступна. Завершіть бій або закрийте інше меню.");}
    FText InvalidSave(){return NSLOCTEXT("Save","Invalid","Збереження пошкоджене або несумісне з поточними даними гри.");}
}
void UTGCampaignSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);Collection.InitializeDependency<UTGHeroStateSubsystem>();Collection.InitializeDependency<UTGQuestSubsystem>();
    if(GEngine)TravelFailureHandle=GEngine->OnTravelFailure().AddUObject(this,&ThisClass::HandleTravelFailure);
}
void UTGCampaignSaveSubsystem::Deinitialize()
{if(GEngine)GEngine->OnTravelFailure().Remove(TravelFailureHandle);Super::Deinitialize();}
bool UTGCampaignSaveSubsystem::ValidSlotId(FName Id)
{
    const FString Name=Id.ToString();if(Id.IsNone() || Name.Len()>48)return false;
    for(TCHAR C:Name)if(!FChar::IsAlnum(C) && C!=TEXT('_'))return false;
    return true;
}
FString UTGCampaignSaveSubsystem::SlotPath(FName Id)
{return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames/Campaign")/(TEXT("FG_")+Id.ToString()+TEXT(".sav")));}
bool UTGCampaignSaveSubsystem::Finish(bool bSuccess,FText Message)
{LastMessage=Message;OnOperationFinished.Broadcast(bSuccess,Message);return bSuccess;}
bool UTGCampaignSaveSubsystem::CheckWorldForSave(FText& Why) const
{
    Why=Unavailable();auto* World=GetWorld();auto* GI=Cast<UJRPGPrototypeGameInstance>(GetGameInstance());
    auto* PC=GI?GI->GetFirstLocalPlayerController():nullptr;auto* Hero=PC?Cast<ACharacter>(PC->GetPawn()):nullptr;
    auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);auto* Camera=PC?PC->FindComponentByClass<UTGExplorationCameraComponent>():nullptr;
    const auto* Menu=UTGSaveMenuLibrary::GetPresenter(PC);const bool bOwnMenu=Menu && Menu->IsMenuOpen() && !Menu->IsLoadOnly();
    if(IsBusy() || !World || !World->IsGameWorld() || !World->GetAuthGameMode<AJRPGExplorationGameMode>() || !GI || GI->IsInBattle()
        || !Hero || !HUD || !HUD->bHUDShown || HUD->GetActiveMenu() || UTGQuestJournalLibrary::IsJournalOpen(PC)
        || !Camera || Camera->GetDialogueCamera() || Camera->GetContextMenu()
        || (World->IsPaused() && !bOwnMenu) || !Hero->GetCharacterMovement()->IsMovingOnGround()
        || GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>()->IsArmyBattleLocked())return false;
    for(TActorIterator<AActor> It(World);It;++It)
    {
        auto* Enemy=It->FindComponentByClass<UTGEnemyHoverComponent>();if(!Enemy || !Enemy->CanBeAttacked())continue;
        float Radius=350;
        TInlineComponentArray<USphereComponent*> Spheres(*It);
        for(auto* Sphere:Spheres)
            if(Sphere->GetFName()==TEXT("DetectionZone"))Radius=Sphere->GetScaledSphereRadius()+100;
        FVector Home=It->GetActorLocation();
        if(const auto* P=FindFProperty<FStructProperty>(It->GetClass(),TEXT("Home Location"));P && P->Struct==TBaseStructure<FVector>::Get())
            Home=*P->ContainerPtrToValuePtr<FVector>(*It);
        if(FVector::Dist2D(Hero->GetActorLocation(),It->GetActorLocation())<Radius || FVector::Dist2D(Hero->GetActorLocation(),Home)<Radius)
        {Why=NSLOCTEXT("Save","EnemyNear","Не можна зберегти гру поруч із ворогом.");return false;}
    }
    return true;
}
bool UTGCampaignSaveSubsystem::CanSaveCampaign() const {FText Why;return CheckWorldForSave(Why);}
FText UTGCampaignSaveSubsystem::GetSaveUnavailableReason() const {FText Why;return CheckWorldForSave(Why)?FText::GetEmpty():Why;}
bool UTGCampaignSaveSubsystem::Capture(UTGCampaignSave* Data) const
{
    auto* GI=Cast<UJRPGPrototypeGameInstance>(GetGameInstance());auto* PC=GI?GI->GetFirstLocalPlayerController():nullptr;
    if(!Data || !GI)return false;
    GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>()->ExportCampaignState(Data->Hero,Data->CollectedTreasures);
    if(!GetGameInstance()->GetSubsystem<UTGQuestSubsystem>()->ExportCampaignState(Data->Quests,Data->EncounterVictories))return false;
    Data->DefeatedEncounters=GI->GetDefeatedEncounters();Data->SavedAt=FDateTime::UtcNow();
    if(PC && PC->GetPawn())
    {
        Data->MapPackage=UWorld::RemovePIEPrefix(PC->GetWorld()->GetOutermost()->GetName());Data->PlayerTransform=PC->GetPawn()->GetActorTransform();
        Data->ControlRotation=PC->GetControlRotation();
        if(auto* Camera=PC->FindComponentByClass<UTGExplorationCameraComponent>())Data->View=Camera->CaptureViewState();
    }
    return true;
}
bool UTGCampaignSaveSubsystem::Validate(const UTGCampaignSave* Data,FString& Why) const
{
    if(!Data || Data->FormatVersion!=1 || Data->SavedAt.GetTicks()<=0 || !Data->MapPackage.StartsWith(TEXT("/Game/"))
        || !FPackageName::DoesPackageExist(Data->MapPackage) || !Data->PlayerTransform.IsValid()
        || Data->PlayerTransform.GetLocation().GetAbsMax()>10000000 || Data->ControlRotation.ContainsNaN()
        || !Data->View.bValid || Data->View.ThirdPersonRotation.ContainsNaN() || Data->View.TopDownRotation.ContainsNaN()
        || !FMath::IsFinite(Data->View.ThirdPersonArmLength) || !FMath::IsFinite(Data->View.TopDownArmLength)
        || Data->View.ThirdPersonArmLength<1 || Data->View.TopDownArmLength<1 || Data->View.TopDownArmLength>10000
        || Data->DefeatedEncounters.Num()>10000)
    {Why=TEXT("Invalid save version, map or view.");return false;}
    const TSet<FName> Defeated(Data->DefeatedEncounters);
    if(Defeated.Num()!=Data->DefeatedEncounters.Num() || Defeated.Contains(NAME_None))return false;
    return GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>()->ValidateCampaignState(Data->Hero,Data->CollectedTreasures,Why)
        && UTGQuestSubsystem::ValidateCampaignState(Data->Quests,Data->EncounterVictories,Data->CollectedTreasures,Why);
}
UTGCampaignSave* UTGCampaignSaveSubsystem::ReadPath(const FString& Path) const
{
    const int64 Length=IFileManager::Get().FileSize(*Path);
    if(Length<CampaignSaveHeaderBytes || Length>CampaignSaveHeaderBytes+MaxPayload)return nullptr;
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path))return nullptr;
    FMemoryReader Reader(Bytes);uint32 Magic=0,Version=0,Size=0,CRC=0;
    Reader<<Magic<<Version<<Size<<CRC;
    if(Magic!=SaveMagic || Version!=EnvelopeVersion || Size!=uint32(Bytes.Num()-CampaignSaveHeaderBytes)
        || FCrc::MemCrc32(Bytes.GetData()+CampaignSaveHeaderBytes,Size)!=CRC)return nullptr;
    TArray<uint8> Payload;Payload.Append(Bytes.GetData()+CampaignSaveHeaderBytes,Size);
    auto* Save=Cast<UTGCampaignSave>(UGameplayStatics::LoadGameFromMemory(Payload));FString Why;
    return Validate(Save,Why)?Save:nullptr;
}
UTGCampaignSave* UTGCampaignSaveSubsystem::ReadSlot(FName Id,bool& bBackup) const
{
    bBackup=false;if(!ValidSlotId(Id))return nullptr;
    if(auto* Save=ReadPath(SlotPath(Id)))return Save;
    if(auto* Save=ReadPath(SlotPath(Id)+TEXT(".bak"))){bBackup=true;return Save;}
    return nullptr;
}
bool UTGCampaignSaveSubsystem::SaveCampaign(FName Id)
{
    FText Why;if(!ValidSlotId(Id) || !CheckWorldForSave(Why))return Finish(false,Why.IsEmpty()?Unavailable():Why);
    auto* Save=NewObject<UTGCampaignSave>(this);FString Error;
    if(!Capture(Save) || !Validate(Save,Error))return Finish(false,NSLOCTEXT("Save","SnapshotFailed","Не вдалося підготувати збереження."));
    TArray<uint8> Payload;if(!UGameplayStatics::SaveGameToMemory(Save,Payload) || Payload.Num()>MaxPayload)return Finish(false,Unavailable());
    TArray<uint8> Bytes;FMemoryWriter Writer(Bytes);uint32 Magic=SaveMagic,Version=EnvelopeVersion,Size=Payload.Num(),CRC=FCrc::MemCrc32(Payload.GetData(),Payload.Num());
    Writer<<Magic<<Version<<Size<<CRC;Writer.Serialize(Payload.GetData(),Payload.Num());Writer.Close();
    const FString Path=SlotPath(Id),Temp=Path+TEXT(".tmp"),Backup=Path+TEXT(".bak");
    auto& Files=IFileManager::Get();Files.MakeDirectory(*FPaths::GetPath(Path),true);
    const bool bWritten=FFileHelper::SaveArrayToFile(Bytes,*Temp) && ReadPath(Temp);
    if(!bWritten){Files.Delete(*Temp);return Finish(false,NSLOCTEXT("Save","WriteFailed","Не вдалося записати збереження."));}
    if(ReadPath(Path) && Files.Copy(*Backup,*Path,true)!=COPY_OK)
    {Files.Delete(*Temp);return Finish(false,NSLOCTEXT("Save","BackupFailed","Не вдалося створити резервну копію. Попереднє збереження не змінено."));}
    if(!Files.Move(*Path,*Temp,true,false,false,true))
    {Files.Delete(*Temp);return Finish(false,NSLOCTEXT("Save","ReplaceFailed","Не вдалося оновити файл збереження."));}
    return Finish(true,NSLOCTEXT("Save","Saved","Гру збережено."));
}
FTGSaveSlotInfo UTGCampaignSaveSubsystem::GetSlotInfo(FName Id) const
{
    FTGSaveSlotInfo Info;Info.SlotId=Id;if(!ValidSlotId(Id))return Info;
    const FString Path=SlotPath(Id);Info.bExists=IFileManager::Get().FileExists(*Path) || IFileManager::Get().FileExists(*(Path+TEXT(".bak")));
    bool bBackup=false;const auto* Data=ReadSlot(Id,bBackup);Info.bLoadable=Data!=nullptr;Info.bRecoveredBackup=bBackup;
    if(Data)
    {
        Info.SavedAt=Data->SavedAt;
        Info.Location=Data->MapPackage.EndsWith(TEXT("L_NavigationPlayground"))?NSLOCTEXT("Save","Playground","Випробувальний майданчик"):NSLOCTEXT("Save","World","Відкритий світ");
        if (bBackup)
            Info.Location=FText::Format(NSLOCTEXT("Save","BackupLocation","{0} — резервна копія"),Info.Location);
        Info.Details=FText::Format(NSLOCTEXT("Save","SlotDetailsColumns","{0}\n{1}"),FText::AsDateTime(Data->SavedAt,TEXT("dd.MM.yyyy HH:mm")),Info.Location);
    }
    else Info.Details=Info.bExists?InvalidSave():NSLOCTEXT("Save","Empty","Порожній слот");
    return Info;
}
TArray<FTGSaveSlotInfo> UTGCampaignSaveSubsystem::GetMenuSlots() const
{return {GetSlotInfo(TEXT("Manual1")),GetSlotInfo(TEXT("Manual2")),GetSlotInfo(TEXT("Manual3")),GetSlotInfo(TEXT("Quick"))};}
void UTGCampaignSaveSubsystem::ApplyData(const UTGCampaignSave* Data,bool bPrepareReturn)
{
    GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>()->ApplyValidatedCampaignState(Data->Hero,Data->CollectedTreasures);
    GetGameInstance()->GetSubsystem<UTGQuestSubsystem>()->ApplyValidatedCampaignState(Data->Quests,Data->EncounterVictories,Data->CollectedTreasures);
    auto* GI=CastChecked<UJRPGPrototypeGameInstance>(GetGameInstance());
    if(bPrepareReturn)GI->PrepareSavedCampaign(Data->DefeatedEncounters,FName(*Data->MapPackage),Data->PlayerTransform,Data->ControlRotation,Data->View);
    else GI->ClearCampaignSession(Data->DefeatedEncounters);
}
bool UTGCampaignSaveSubsystem::LoadCampaign(FName Id)
{
    auto* GI=Cast<UJRPGPrototypeGameInstance>(GetGameInstance());auto* PC=GI?GI->GetFirstLocalPlayerController():nullptr;
    auto* Hero=GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>();
    const auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);const auto* Camera=PC?PC->FindComponentByClass<UTGExplorationCameraComponent>():nullptr;
    if(IsBusy() || !GI || !PC || (GI->IsInBattle() && !GI->HasCampaignDefeat())
        || Hero->IsArmyBattleLocked()
        || (HUD && HUD->GetActiveMenu()) || UTGQuestJournalLibrary::IsJournalOpen(PC)
        || (Camera && (Camera->GetContextMenu() || Camera->GetDialogueCamera())))return Finish(false,Unavailable());
    bool bBackup=false;auto* Data=ReadSlot(Id,bBackup);
    if(!Data)return Finish(false,GetSlotInfo(Id).bExists?InvalidSave():NSLOCTEXT("Save","NoFile","У цьому слоті немає збереження."));
    PreviousCampaign=NewObject<UTGCampaignSave>(this);if(!Capture(PreviousCampaign)){PreviousCampaign=nullptr;return Finish(false,Unavailable());}
    bLoadingFromDefeat=GI->HasCampaignDefeat();
    PendingLoad=Data;LoadStarted=FPlatformTime::Seconds();
    if(auto* Menu=UTGSaveMenuLibrary::GetPresenter(PC))Menu->CloseMenu(true);
    ApplyData(Data,true);
    // Older saves may have been made before the campaign gave the player a starter squad.
    if(bLoadingFromDefeat && Data->Hero.Army.IsEmpty())
        Hero->TryAddUnits(TEXT("Human_Peasant"),1);
    LastMessage=NSLOCTEXT("Save","Loading","Завантаження…");
    UGameplayStatics::OpenLevel(this,FName(*Data->MapPackage),true);
    return true;
}
bool UTGCampaignSaveSubsystem::ContinueLatest()
{
    FTGSaveSlotInfo Latest;
    for(const auto& Info:GetMenuSlots())if(Info.bLoadable && (!Latest.bLoadable || Info.SavedAt>Latest.SavedAt))Latest=Info;
    return Latest.bLoadable?LoadCampaign(Latest.SlotId):Finish(false,NSLOCTEXT("Save","NoSaves","Збережень поки немає."));
}
void UTGCampaignSaveSubsystem::Tick(float DeltaTime)
{
    if(!PendingLoad)return;
    if(FPlatformTime::Seconds()-LoadStarted>120){FailLoad();return;}
    auto* GI=Cast<UJRPGPrototypeGameInstance>(GetGameInstance());auto* World=GetWorld();
    if(!World || UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())!=PendingLoad->MapPackage || GI->HasPendingReturn())return;
    auto* PC=GI->GetFirstLocalPlayerController();auto* HUD=UTGExplorationHUDLibrary::GetPresenter(PC);
    if(!PC || !PC->GetPawn() || !HUD || !HUD->bHUDShown)return;
    PendingLoad=nullptr;PreviousCampaign=nullptr;bLoadingFromDefeat=false;
    Finish(true,NSLOCTEXT("Save","Loaded","Гру завантажено."));
}
void UTGCampaignSaveSubsystem::FailLoad()
{
    if(PreviousCampaign)ApplyData(PreviousCampaign,false);
    PendingLoad=nullptr;PreviousCampaign=nullptr;
    if(bLoadingFromDefeat)
        CastChecked<UJRPGPrototypeGameInstance>(GetGameInstance())->ShowCampaignDefeat();
    bLoadingFromDefeat=false;
    if(auto* Hero=GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>())Hero->OnHeroStateChanged.Broadcast();
    Finish(false,NSLOCTEXT("Save","LoadFailed","Не вдалося завантажити світ. Попередні дані кампанії відновлено."));
}
void UTGCampaignSaveSubsystem::HandleTravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Error)
{if(PendingLoad && (!World || World->GetGameInstance()==GetGameInstance()))FailLoad();}
bool UTGCampaignSaveSubsystem::StartNewCampaign()
{
    auto* GI=Cast<UJRPGPrototypeGameInstance>(GetGameInstance());auto* Hero=GetGameInstance()->GetSubsystem<UTGHeroStateSubsystem>();
    if(IsBusy() || !GI || GI->IsInBattle() || Hero->IsArmyBattleLocked() || !FPackageName::DoesPackageExist(GetNewGameMap().ToString()))return false;
    GI->ClearCampaignSession();Hero->ResetToInitialState();GetGameInstance()->GetSubsystem<UTGQuestSubsystem>()->ClearCampaignState();return true;
}
FName UTGCampaignSaveSubsystem::GetNewGameMap()
{
    FString Map;GConfig->GetString(TEXT("/Script/TheGame.TGCampaignSaveSubsystem"),TEXT("NewGameMap"),Map,GGameIni);
    return FName(*(Map.IsEmpty()?FString(TEXT("/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground")):Map));
}
TStatId UTGCampaignSaveSubsystem::GetStatId() const
{RETURN_QUICK_DECLARE_CYCLE_STAT(UTGCampaignSaveSubsystem,STATGROUP_Tickables);}
