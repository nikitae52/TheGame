#include "QuestJournal/TGQuestJournalReview.h"
#if WITH_EDITOR
#include "Components/Widget.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Widgets/SWindow.h"
#include "UObject/UnrealType.h"
#include "Editor.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#endif
bool UTGQuestJournalReview::StartPreviewPIE(int32 Width,int32 Height)
{
#if WITH_EDITOR
    if(!GEditor||GEditor->PlayWorld)return false;
    auto* Settings=DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(),GetTransientPackage());
    Settings->NewWindowWidth=Width;Settings->NewWindowHeight=Height;Settings->NewWindowPosition=FIntPoint(30,30);Settings->SetPlayNetMode(PIE_Standalone);
    FRequestPlaySessionParams Params;Params.EditorPlaySettings=Settings;Params.SessionDestination=EPlaySessionDestinationType::InProcess;Params.WorldType=EPlaySessionWorldType::PlayInEditor;
    Params.bAllowOnlineSubsystem=false;Params.GlobalMapOverride=TEXT("/Game/UI/QuestJournal/Demo/L_QuestJournalPreview");
    GEditor->RequestPlaySession(Params);return true;
#else
    return false;
#endif
}
void UTGQuestJournalReview::StopPreviewPIE()
{
#if WITH_EDITOR
    if(GEditor)GEditor->RequestEndPlayMap();
#endif
}
bool UTGQuestJournalReview::ResizePreview(UWidget* Target,int32 Width,int32 Height)
{
#if WITH_EDITOR
    if(!Target)return false;
    if(auto Window=FSlateApplication::Get().FindWidgetWindow(Target->TakeWidget()))
    {
        int32 CurrentX=0,CurrentY=0;
        if(auto* Widget=Cast<UUserWidget>(Target))if(auto* PC=Widget->GetOwningPlayer())PC->GetViewportSize(CurrentX,CurrentY);
        const auto CurrentWindow=Window->GetClientSizeInScreen();
        Window->Resize(CurrentX>0&&CurrentY>0?CurrentWindow+FVector2D(Width-CurrentX,Height-CurrentY):FVector2D(Width,Height));return true;
    }
#endif
    return false;
}
bool UTGQuestJournalReview::PrepareWidgetBlueprint(UObject* Asset)
{
#if WITH_EDITOR
    if(!Asset||!Asset->GetPathName().StartsWith(TEXT("/Game/UI/QuestJournal/")))return false;
    if(auto* Map=FindFProperty<FMapProperty>(Asset->GetClass(),TEXT("WidgetVariableNameToGuidMap")))
    {
        FScriptMapHelper Helper(Map,Map->ContainerPtrToValuePtr<void>(Asset));Helper.EmptyValues();return true;
    }
#endif
    return false;
}
FString UTGQuestJournalReview::Pointer(UWidget* Target,float X,float Y,const FString& Action,float WheelDelta)
{
#if WITH_EDITOR
    if(!Target)return TEXT("No target");
    auto& App=FSlateApplication::Get();auto Window=App.FindWidgetWindow(Target->TakeWidget());if(!Window)return TEXT("No window");
    FWidgetPath TargetPath;if(!App.GeneratePathToWidgetUnchecked(Target->TakeWidget(),TargetPath))return TEXT("No target geometry");
    const auto G=TargetPath.Widgets.Last().Geometry;const auto P=G.LocalToAbsolute(G.GetLocalSize()*FVector2D(X,Y));
    const auto Path=App.LocateWindowUnderMouse(P,{Window.ToSharedRef()},true);if(!Path.IsValid())return TEXT("No path");
    FString Types;for(int32 I=0;I<Path.Widgets.Num();++I)Types+=Path.Widgets[I].Widget->GetTypeAsString()+TEXT("/");
    static FVector2D PreviousPos=FVector2D::ZeroVector;
    const FPointerEvent Up(FSlateApplication::CursorPointerIndex,P,PreviousPos,TSet<FKey>{},EKeys::LeftMouseButton,WheelDelta,FModifierKeysState());
    const FPointerEvent Down(FSlateApplication::CursorPointerIndex,P,PreviousPos,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,WheelDelta,FModifierKeysState());
    PreviousPos=P;
    bool Handled=false;
    if(Action==TEXT("click")){App.RoutePointerMoveEvent(Path,Up,true);Handled=App.RoutePointerDownEvent(Path,Down).IsEventHandled();Handled|=App.RoutePointerUpEvent(Path,Up).IsEventHandled();}
    else if(Action==TEXT("down"))Handled=App.RoutePointerDownEvent(Path,Down).IsEventHandled();
    else if(Action==TEXT("up"))Handled=App.RoutePointerUpEvent(Path,Up).IsEventHandled();
    else if(Action==TEXT("drag"))Handled=App.RoutePointerMoveEvent(Path,Down,false);
    else if(Action==TEXT("wheel"))Handled=App.RouteMouseWheelOrGestureEvent(Path,Up).IsEventHandled();
    else App.RoutePointerMoveEvent(Path,Up,true);
    return FString::Printf(TEXT("%s|%s"),Handled?TEXT("Handled"):TEXT("Unhandled"),*Types);
#else
    return TEXT("Editor only");
#endif
}
bool UTGQuestJournalReview::Key(const FString& Name,bool bDown,bool bShift)
{
#if WITH_EDITOR
    auto& App=FSlateApplication::Get();const FModifierKeysState Mods(bShift,false,false,false,false,false,false,false,false);
    const FKeyEvent Event(FKey(*Name),Mods,0,false,0,0);
    return bDown?App.ProcessKeyDownEvent(Event):App.ProcessKeyUpEvent(Event);
#else
    return false;
#endif
}
bool UTGQuestJournalReview::Screenshot(UWidget* Target,const FString& Filename)
{
#if WITH_EDITOR
    if(!Target)return false;
    const FString Full=FPaths::ConvertRelativePathToFull(Filename);
    if(!FPaths::IsUnderDirectory(Full,FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir())))return false;
    TArray<FColor> Pixels;FIntVector Size;
    if(!FSlateApplication::Get().TakeScreenshot(Target->TakeWidget(),Pixels,Size))return false;
    TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,PNG);return FFileHelper::SaveArrayToFile(PNG,*Full);
#else
    return false;
#endif
}
FString UTGQuestJournalReview::InputPolicy(APlayerController* PC)
{
#if WITH_EDITOR
    if(!PC||!PC->GetLocalPlayer()||!PC->GetLocalPlayer()->ViewportClient)return TEXT("No local player");
    auto* Viewport=PC->GetLocalPlayer()->ViewportClient.Get();
    return FString::Printf(TEXT("%s;Move=%d;Look=%d;Cursor=%d;IgnoreViewport=%d;Capture=%d;Lock=%d"),*PC->GetCurrentInputModeDebugString(),PC->IsMoveInputIgnored(),PC->IsLookInputIgnored(),PC->bShowMouseCursor,Viewport->IgnoreInput(),int32(Viewport->GetMouseCaptureMode()),int32(Viewport->GetMouseLockMode()));
#else
    return TEXT("Editor only");
#endif
}
FVector4 UTGQuestJournalReview::Bounds(UWidget* Target)
{
#if WITH_EDITOR
    FWidgetPath Path;
    if(Target&&FSlateApplication::Get().GeneratePathToWidgetUnchecked(Target->TakeWidget(),Path))
    {
        const auto G=Path.Widgets.Last().Geometry;const auto P=G.LocalToAbsolute(FVector2D::ZeroVector);const auto S=G.GetDrawSize();
        return FVector4(P.X,P.Y,S.X,S.Y);
    }
#endif
    return FVector4(0,0,0,0);
}
