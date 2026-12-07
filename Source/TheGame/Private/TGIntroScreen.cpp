#include "TGIntroScreen.h"
#include "TGCampaignSave.h"
#include "TGSaveMenu.h"
#include "TGIntroPromptWidget.h"
#include "TGMainMenuWidget.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace
{
    constexpr float FadeDuration = 0.85f;
}

ATGIntroGameMode::ATGIntroGameMode()
{
    PlayerControllerClass = ATGIntroController::StaticClass();
    HUDClass = ATGIntroHUD::StaticClass();
    DefaultPawnClass = nullptr;
}
ATGIntroHUD::ATGIntroHUD()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Art(TEXT("/Game/Intro/Atmosphere/M_IntroAtmosphere"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Flake(TEXT("/Game/Intro/Textures/T_Snow"));
    static ConstructorHelpers::FObjectFinder<UFont> Font(TEXT("/Engine/EngineFonts/Roboto"));
    Illustration = Art.Object; Snow = Flake.Object; Lettering = Font.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MenuArt(TEXT("/Game/Intro/UndeadMenu/M_UndeadArmy"));
    MenuIllustration = MenuArt.Object;
    PromptWidgetClass=TSoftClassPtr<UTGIntroPromptWidget>(FSoftObjectPath(TEXT("/Game/Intro/UI/WBP_IntroPrompt.WBP_IntroPrompt_C")));
}
void ATGIntroHUD::BeginPlay()
{
    Super::BeginPlay();
    StartTime = GetWorld()->GetTimeSeconds();
    bMenu = GetWorld()->GetMapName().Contains(TEXT("L_MainMenu"));
    if (Illustration && bMenu) Animated = UMaterialInstanceDynamic::Create(Illustration, this);
    if (MenuIllustration && !bMenu) Animated = UMaterialInstanceDynamic::Create(MenuIllustration, this);
    if(bMenu)
    {
        UClass* MenuClass=LoadClass<UTGMainMenuWidget>(nullptr,TEXT("/Game/Intro/UI/FantasyMenu/WBP_MainMenu.WBP_MainMenu_C"));
        MenuWidget=CreateWidget<UTGMainMenuWidget>(PlayerOwner,MenuClass?MenuClass:UTGMainMenuWidget::StaticClass());
        if(MenuWidget)
        {
            MenuWidget->AddToViewport(20);
            PlayerOwner->bShowMouseCursor=true;
            FInputModeGameAndUI Mode;Mode.SetWidgetToFocus(MenuWidget->TakeWidget());Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PlayerOwner->SetInputMode(Mode);
        }
    }
    else
    {
        UClass* WidgetClass=PromptWidgetClass.LoadSynchronous();
        PromptWidget=CreateWidget<UTGIntroPromptWidget>(PlayerOwner,WidgetClass?WidgetClass:UTGIntroPromptWidget::StaticClass());
        if (PromptWidget)
        {
            PromptWidget->AddToViewport(20);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("INTRO: Ready map=%s material=%s snow=%d menu=%d"), *GetWorld()->GetMapName(), *GetNameSafe(bMenu ? Illustration.Get() : MenuIllustration.Get()), Snow != nullptr, bMenu);
}
void ATGIntroHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(TravelTimer);
    if (PromptWidget) { PromptWidget->RemoveFromParent(); PromptWidget=nullptr; }
    if (MenuWidget) { MenuWidget->RemoveFromParent(); MenuWidget=nullptr; }
    Super::EndPlay(EndPlayReason);
}
void ATGIntroController::BeginPlay()
{
    Super::BeginPlay();
    bShowMouseCursor = GetWorld()->GetMapName().Contains(TEXT("L_MainMenu"));
    if(bShowMouseCursor)SetInputMode(FInputModeGameAndUI());else SetInputMode(FInputModeGameOnly());
}
bool ATGIntroController::InputKey(const FInputKeyEventArgs& Params)
{
    if (Params.Event == IE_Pressed && !Params.Key.IsAxis1D() && !Params.Key.IsAxis2D() && !Params.Key.IsAxis3D())
    {
        if (ATGIntroHUD* Intro = Cast<ATGIntroHUD>(GetHUD()))
        {
            if (Intro->IsMenu())
            {
                if(Intro->HandleMenuKey(Params.Key))return true;
                return Super::InputKey(Params);
            }
            else Intro->Accept();
            return true;
        }
    }
    return Super::InputKey(Params);
}
bool ATGIntroHUD::HandleMenuKey(FKey Key)
{
    if(const auto* Saves=UTGSaveMenuLibrary::GetPresenter(GetOwningPlayerController());Saves && Saves->IsMenuOpen())return false;
    return FadeStart<0 && MenuWidget && MenuWidget->HandleKey(Key);
}
void ATGIntroHUD::Accept()
{
    const float T = GetWorld()->GetTimeSeconds() - StartTime;
    if (FadeStart < 0 && T > .5f)
    {
        if(bMenu)if(auto* Saves=GetGameInstance()->GetSubsystem<UTGCampaignSaveSubsystem>();Saves && !Saves->StartNewCampaign())return;
        if(bMenu && MenuWidget)MenuWidget->SetIsEnabled(false);
        FadeStart = T;
        GetWorldTimerManager().SetTimer(TravelTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            UGameplayStatics::OpenLevel(this, bMenu ? UTGCampaignSaveSubsystem::GetNewGameMap() : FName(TEXT("/Game/Intro/L_MainMenu")));
        }), FadeDuration, false);
        UE_LOG(LogTemp, Display, TEXT("INTRO: Input accepted; fading to %s"), bMenu ? TEXT("gameplay") : TEXT("main menu"));
    }
}
void ATGIntroHUD::Label(const FString& Text, float X, float Y, float Size, float Alpha)
{
    Canvas->K2_DrawText(Lettering ? Lettering.Get() : GEngine->GetLargeFont(), Text, FVector2D(X,Y), FVector2D(Size*2.5f,Size*2.5f), FLinearColor(.91f,.84f,.66f,Alpha), .5f, FLinearColor(0,0,0,.95f), FVector2D(2,2), true, true, true, FLinearColor(0,0,0,.9f));
}
void ATGIntroHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;
    const float T = GetWorld()->GetTimeSeconds() - StartTime;
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    FString AtmosphereMode=TEXT("FINAL");
    FParse::Value(FCommandLine::Get(),TEXT("IntroMode="),AtmosphereMode);
    const float DebugMode=AtmosphereMode==TEXT("CLOUDS_ONLY")?1.f:AtmosphereMode==TEXT("FOG_ONLY")?2.f:0.f;
    // Keep the complete visual profile with its illustration, independently of screen role.
    const bool bUndead = !bMenu;
    // Cover, with 0.3% safety overscan. Bias horizontal crop toward the king.
    // Original screen framing, independent of the overlaid menu's layout.
    const float S = FMath::Max(W / 1920.f, H / 1080.f)*1.003f;
    const float UIScale=FMath::Min(W/1920.f,H/1080.f);
    const FVector2D Extent(1920*S,1080*S), Origin((W-Extent.X)*(bUndead?.47f:.20f),(H-Extent.Y)*(bUndead?.34f:.08f));
    DrawRect(FLinearColor(.006f,.009f,.016f,1),0,0,W,H);
    if (Animated)
    {
        float RenderTime=T;
        FParse::Value(FCommandLine::Get(),TEXT("IntroAt="),RenderTime);
        if (bUndead)
        {
            FParse::Value(FCommandLine::Get(),TEXT("MenuAt="),RenderTime);
            if (FParse::Param(FCommandLine::Get(),TEXT("MenuReview"))) RenderTime=FMath::Clamp(ReviewFrame,0,3)*5.f;
            if (FParse::Param(FCommandLine::Get(),TEXT("MenuRecord"))) RenderTime=RecordingFrame/30.f;
            for (const TCHAR* Name : {TEXT("Cloth"),TEXT("Cloud"),TEXT("Fog"),TEXT("Crystal")})
                Animated->SetScalarParameterValue(FName(FString(Name)+TEXT("Strength")),FParse::Param(FCommandLine::Get(),*(FString(TEXT("MenuNo"))+Name))?0.f:1.f);
        }
        Animated->SetScalarParameterValue(TEXT("IntroTime"), RenderTime);
        Animated->SetScalarParameterValue(TEXT("DebugMode"), DebugMode);
        const bool NoAtmosphere=FParse::Param(FCommandLine::Get(),TEXT("IntroAtmosphereOff"));
        Animated->SetVectorParameterValue(TEXT("AtmosphereControls"),FLinearColor(
            NoAtmosphere||FParse::Param(FCommandLine::Get(),TEXT("IntroNoClouds"))?0.f:1.f,
            NoAtmosphere||FParse::Param(FCommandLine::Get(),TEXT("IntroNoFog"))?0.f:1.f,
            NoAtmosphere||FParse::Param(FCommandLine::Get(),TEXT("IntroNoMagic"))?0.f:1.f,0.f));
        Canvas->K2_DrawMaterial(Animated, Origin, Extent, FVector2D::ZeroVector);
    }
    // Three depth populations, deterministic independent trajectories; same texture batches on Canvas.
    float SnowTime=T;
    if (bUndead && FParse::Param(FCommandLine::Get(),TEXT("MenuReview"))) SnowTime=FMath::Clamp(ReviewFrame,0,3)*5.f;
    if (bUndead && FParse::Param(FCommandLine::Get(),TEXT("MenuRecord"))) SnowTime=RecordingFrame/30.f;
    if (Snow && DebugMode==0 && !FParse::Param(FCommandLine::Get(),TEXT("IntroNoSnow")) && !(bUndead && FParse::Param(FCommandLine::Get(),TEXT("MenuNoSnow")))) for (int32 I=0; I<(bUndead?480:390); ++I)
    {
        const int32 Layer = I<(bUndead?270:210) ? 0 : I<(bUndead?443:360) ? 1 : 2;
        const float Seed = FMath::Frac((I+1)*.61803398875f);
        const float R = FMath::Frac((I+1)*.754877666f);
        const float Speed = Layer==0 ? .016f+R*.013f : Layer==1 ? .043f+R*.035f : .10f+R*.07f;
        const float Drift = Layer==0 ? .009f : Layer==1 ? .024f : .055f;
        const float V = FMath::Frac(R+SnowTime*Speed);
        // Integrate periodic wind: direction changes smoothly, never snaps a particle to a new path.
        const float Wind = SnowTime*.55f+.70f*FMath::Sin(SnowTime*.36f)+.22f*FMath::Sin(SnowTime*.81f);
        const float U = FMath::Frac(Seed+(bUndead?-1.f:1.f)*Wind*Drift+.012f*FMath::Sin(SnowTime*(.45f+R*.5f)+I*2.1f));
        const float Edge = FMath::Clamp(FMath::Min(FMath::Min(V,1-V),FMath::Min(U,1-U))*30.f,0.f,1.f);
        const float D = (Layer==0 ? 2.4f+R*2.1f : Layer==1 ? 4.2f+R*4.5f : 11.f+R*16.f)*S;
        float A = (Layer==0 ? .62f : Layer==1 ? .80f : .53f)*Edge;
        if (U>.23f && U<.43f && V<.45f) A*=.55f;
        if (bUndead && U>.39f && U<.54f && V<.55f) A*=.50f;
        DrawTexture(Snow,Origin.X+U*Extent.X,Origin.Y+V*Extent.Y,D,D*(Layer==1?1.25f:1.f),0,0,1,1,FLinearColor(.86f,.93f,1,A));
    }
    // UI is anchored to the viewport, never to the cropped image rectangle.
    if (DebugMode==0 && !bMenu)
    {
    const float TextY = bMenu ? H*.32f : H*.935f;
    const float TextX = bMenu ? W*.78f : W*.5f;
    if (bMenu) DrawRect(FLinearColor(.012f,.018f,.035f,.58f),TextX-240*UIScale,TextY-103*UIScale,480*UIScale,174*UIScale);
    DrawRect(FLinearColor(.7f,.57f,.34f,.6f),TextX-165*S,TextY-33*S,145*S,1*S);
    DrawRect(FLinearColor(.7f,.57f,.34f,.6f),TextX+20*S,TextY-33*S,145*S,1*S);
    DrawLine(TextX-5*S,TextY-33*S,TextX,TextY-38*S,FLinearColor(.8f,.68f,.43f),S);
    DrawLine(TextX,TextY-38*S,TextX+5*S,TextY-33*S,FLinearColor(.8f,.68f,.43f),S);
    DrawLine(TextX+5*S,TextY-33*S,TextX,TextY-28*S,FLinearColor(.8f,.68f,.43f),S);
    DrawLine(TextX,TextY-28*S,TextX-5*S,TextY-33*S,FLinearColor(.8f,.68f,.43f),S);
    }
    if (PromptWidget)
    {
        float UIAlpha=FadeStart>=0?FMath::Clamp((T-FadeStart)/FadeDuration,0.f,1.f):0.f;
        UIAlpha=UIAlpha*UIAlpha*(3-2*UIAlpha);
        PromptWidget->SetPromptState(T,UIAlpha,DebugMode==0);
    }
    if (MenuWidget)
    {
        const float In=FMath::Clamp(T/1.1f,0.f,1.f);
        const float Out=FadeStart>=0?FMath::Clamp((T-FadeStart)/FadeDuration,0.f,1.f):0.f;
        MenuWidget->SetRenderOpacity(In*In*(3-2*In)*(1-Out*Out*(3-2*Out)));
        MenuWidget->SetVisibility(FParse::Param(FCommandLine::Get(),TEXT("MenuHideUI"))?ESlateVisibility::Collapsed:ESlateVisibility::SelfHitTestInvisible);
        MenuWidget->SetIsEnabled(FadeStart<0);
    }
    // A short fade-in on the second map complements the existing intro fade-out.
    if (bMenu && T<1.1f && !FParse::Param(FCommandLine::Get(),TEXT("MenuReview")) && !FParse::Param(FCommandLine::Get(),TEXT("MenuRecord")))
    {
        const float A=FMath::Clamp(T/1.1f,0.f,1.f);
        DrawRect(FLinearColor(0,0,0,1-A*A*(3-2*A)),0,0,W,H);
    }
    if (FadeStart >= 0)
    {
        float A = FMath::Clamp((T-FadeStart)/FadeDuration,0.f,1.f); A = A*A*(3-2*A);
        DrawRect(FLinearColor(0,0,0,A),0,0,W,H);
    }
    // Deterministic second-screen captures, independent of shader warm-up and load time.
    FString MenuCaptureDir=TEXT("C:/Unreal projects/TheGame/Saved/IntroSource/UndeadMenu/Review");
    FParse::Value(FCommandLine::Get(),TEXT("MenuCaptureDir="),MenuCaptureDir);
    if (bMenu && FParse::Param(FCommandLine::Get(),TEXT("MenuReview")))
    {
        if (ReviewFrame<4 && T>2.f+ReviewFrame*1.5f)
        {
            FScreenshotRequest::RequestScreenshot(MenuCaptureDir/FString::Printf(TEXT("menu_%02d_%dx%d.png"),ReviewFrame*5,int32(W),int32(H)),true,false);
            UE_LOG(LogTemp,Display,TEXT("MENU_REVIEW: time=%d material=%s"),ReviewFrame*5,Animated?*Animated->GetName():TEXT("MISSING"));
            ++ReviewFrame;
        }
        if (ReviewFrame>=4 && T>8) PlayerOwner->ConsoleCommand(TEXT("quit"));
    }
    if (bMenu && FParse::Param(FCommandLine::Get(),TEXT("MenuRecord")))
    {
        if (RecordingFrame<=450)
        {
            FScreenshotRequest::RequestScreenshot(MenuCaptureDir/TEXT("Recording")/FString::Printf(TEXT("frame_%04d.png"),RecordingFrame),false,false);
            ++RecordingFrame;
        }
        else PlayerOwner->ConsoleCommand(TEXT("quit"));
    }
    FString MenuTransition;
    if (FParse::Value(FCommandLine::Get(),TEXT("MenuTransition="),MenuTransition))
    {
        if (!bMenu && T>2 && !bCaptured)
        { bCaptured=true; FScreenshotRequest::RequestScreenshot(MenuCaptureDir/(TEXT("intro_")+MenuTransition+TEXT(".png")),true,false); }
        if (!bMenu && T>3 && !bTested)
        {
            bTested=true;
            FKey Key=EKeys::Enter;
            if(MenuTransition==TEXT("Mouse"))Key=EKeys::LeftMouseButton;
            if(MenuTransition==TEXT("RightMouse"))Key=EKeys::RightMouseButton;
            if(MenuTransition==TEXT("MiddleMouse"))Key=EKeys::MiddleMouseButton;
            if(MenuTransition==TEXT("Gamepad"))Key=EKeys::Gamepad_FaceButton_Bottom;
            for (int32 Press=0; Press<8; ++Press)
                PlayerOwner->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1));
        }
        if(!bMenu && FadeStart>=0 && T-FadeStart>.42f && !bTextFadeCaptured)
        { bTextFadeCaptured=true; FScreenshotRequest::RequestScreenshot(MenuCaptureDir/(TEXT("fade_")+MenuTransition+TEXT(".png")),true,false); }
        if(bMenu && T>2 && !bCaptured)
        { bCaptured=true; FScreenshotRequest::RequestScreenshot(MenuCaptureDir/(TEXT("arrived_")+MenuTransition+TEXT(".png")),true,false); }
        if(bMenu && T>3) { UE_LOG(LogTemp,Display,TEXT("MENU_TRANSITION: PASS input=%s art=%d prompt=%d"),*MenuTransition,Animated!=nullptr,PromptWidget!=nullptr); PlayerOwner->ConsoleCommand(TEXT("quit")); }
    }
    // Opt-in visual review captures the actual intro, with an optional snow-free isolation pass.
    const bool Review=FParse::Param(FCommandLine::Get(),TEXT("IntroReview"));
    FString IntroReviewDir=FPaths::ProjectSavedDir()/TEXT("IntroWork/V4");
    FParse::Value(FCommandLine::Get(),TEXT("IntroCaptureDir="),IntroReviewDir);
    if (Review && !bMenu)
    {
        static const float Times[]={0,5,10,15};
        const FString Prefix=DebugMode>0?AtmosphereMode:FParse::Param(FCommandLine::Get(),TEXT("IntroNoSnow"))?TEXT("clean"):TEXT("full");
        if (ReviewFrame<4 && T>=Times[ReviewFrame])
        {
            const FString Name=FString::Printf(TEXT("%s_%02d_%dx%d.png"),*Prefix,int32(Times[ReviewFrame]),int32(W),int32(H));
            FScreenshotRequest::RequestScreenshot(IntroReviewDir/Name,true,false);
            UE_LOG(LogTemp,Display,TEXT("INTRO_REVIEW: %s time=%.3f material_time=%.3f snow=%d"),*Name,T,Animated?Animated->K2_GetScalarParameterValue(TEXT("IntroTime")):-1.f,Prefix==TEXT("full")?390:0);
            ++ReviewFrame;
        }
        if (T>16 && !bTested)
        {
            bTested=true;
            PlayerOwner->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter,IE_Pressed,1));
        }
    }
    if (Review && bMenu && T>2)
    {
        if (!bCaptured) { bCaptured=true; FScreenshotRequest::RequestScreenshot(IntroReviewDir/TEXT("menu_neutral.png"),true,false); }
        if (T>3) { UE_LOG(LogTemp,Display,TEXT("INTRO_REVIEW: PASS intro to neutral menu"));PlayerOwner->ConsoleCommand(TEXT("quit")); }
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("IntroRecord")) && !bMenu && T<20.05f && T>=RecordingFrame/15.f)
    {
        const FString Folder=DebugMode>0?AtmosphereMode:TEXT("Recording");
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("IntroWork/V4")/Folder/FString::Printf(TEXT("frame_%04d.png"),RecordingFrame),false,false);
        ++RecordingFrame;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("IntroRecord")) && T>20.2f) PlayerOwner->ConsoleCommand(TEXT("quit"));
    // Opt-in smoke test, never active in normal play.
    if (FParse::Param(FCommandLine::Get(),TEXT("IntroTextReview")))
    {
        // Absolute project path is supplied by the test runner; include Slate UI in screenshots.
        FString CaptureDir=FPaths::ProjectSavedDir()/TEXT("IntroWork/V5Text");
        FParse::Value(FCommandLine::Get(),TEXT("IntroCaptureDir="),CaptureDir);
        if (T>2 && !bCaptured)
        {
            bCaptured=true;
            const FString Name=FString::Printf(TEXT("%s_%dx%d.png"),bMenu?TEXT("menu"):TEXT("text"),int32(W),int32(H));
            FScreenshotRequest::RequestScreenshot(CaptureDir/Name,true,false);
            UE_LOG(LogTemp,Display,TEXT("INTRO_UI_CAPTURE: %s time=%.3f widget=%d"),*Name,T,PromptWidget!=nullptr);
        }
        if (!bMenu && T>4 && !bTested)
        {
            bTested=true;
            PlayerOwner->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter,IE_Pressed,1));
        }
        if (!bMenu && FadeStart>=0 && T-FadeStart>.4f && !bTextFadeCaptured)
        {
            bTextFadeCaptured=true;
            FScreenshotRequest::RequestScreenshot(CaptureDir/FString::Printf(TEXT("fade_%dx%d.png"),int32(W),int32(H)),true,false);
        }
        if (bMenu && T>3) { UE_LOG(LogTemp,Display,TEXT("INTRO_UI_TEST: PASS menu reached; prompt=%d"),PromptWidget!=nullptr);PlayerOwner->ConsoleCommand(TEXT("quit")); }
    }
    FString Test;
    if (FParse::Value(FCommandLine::Get(),TEXT("IntroTest="),Test))
    {
        if (T>2 && !bCaptured)
        {
            bCaptured=true;
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("IntroWork")/(bMenu ? TEXT("menu.png") : TEXT("intro_")+Test+TEXT(".png")),false,false);
        }
        if (!bMenu && T>4 && !bTested)
        {
            bTested=true;
            const FKey Key=Test==TEXT("Mouse")? EKeys::LeftMouseButton : Test==TEXT("Gamepad")?EKeys::Gamepad_FaceButton_Bottom:EKeys::Enter;
            for (int32 Press=0; Press<8; ++Press)
                PlayerOwner->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1));
        }
        if (bMenu && T>3) { UE_LOG(LogTemp,Display,TEXT("INTRO_TEST: PASS transition reached main menu")); PlayerOwner->ConsoleCommand(TEXT("quit")); }
    }
}
