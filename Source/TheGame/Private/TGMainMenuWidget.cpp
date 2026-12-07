#include "TGMainMenuWidget.h"
#include "TGIntroScreen.h"
#include "TGCampaignSave.h"
#include "TGSaveMenu.h"
#include "TGSettingsWidget.h"
#include "TGSettingsText.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

void UTGFantasyMenuButton::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    Button=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("FantasyButton"));
    WidgetTree->RootWidget=Button;
    Button->SetClickMethod(EButtonClickMethod::DownAndUp);
    Button->OnHovered.AddDynamic(this,&ThisClass::Hovered);
    Button->OnClicked.AddDynamic(this,&ThisClass::Clicked);
    Button->OnPressed.AddDynamic(this,&ThisClass::Pressed);
    Button->OnReleased.AddDynamic(this,&ThisClass::Released);
    Label=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Caption"));
    Label->SetJustification(ETextJustify::Center);
    Label->SetVisibility(ESlateVisibility::HitTestInvisible);
    Label->SetShadowOffset(FVector2D(0,1));
    Label->SetShadowColorAndOpacity(FLinearColor(0,0,0,.95f));
    Button->AddChild(Label);
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}
void UTGFantasyMenuButton::Configure(UTGMainMenuWidget* InMenu,int32 InIndex,const FText& Caption,UFont* Font)
{
    Menu=InMenu; Index=InIndex;
    Label->SetText(Caption);
    FSlateFontInfo Info(Font,34.f);
    Info.OutlineSettings.OutlineSize=1;
    Info.OutlineSettings.OutlineColor=FLinearColor(.035f,.025f,.012f,.85f);
    Label->SetFont(Info);
    const FString Position=Index==0?TEXT("Top"):Index==4?TEXT("Bottom"):TEXT("Middle");
    for(const TCHAR* State:{TEXT("Normal"),TEXT("Highlighted"),TEXT("Pressed")})
        Frames.Add(LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/Intro/UI/FantasyMenu/T_Menu_")+Position+TEXT("_")+State)));
    SetSelected(Index==0);
}
void UTGFantasyMenuButton::SetSelected(bool bSelected)
{
    bActive=bSelected;
    auto Brush=[&](int32 Frame)
    {
        FSlateBrush B;B.SetResourceObject(Frames.IsValidIndex(Frame)?Frames[Frame].Get():nullptr);
        B.DrawAs=ESlateBrushDrawType::Image;B.ImageSize=FVector2D(1024,224);
        return B;
    };
    FButtonStyle Style;
    // Hover transfers selection; stale pointer hover must not compete with keyboard focus.
    Style.SetNormal(Brush(bSelected?1:0));Style.SetHovered(Brush(bSelected?1:0));Style.SetPressed(Brush(2));Style.SetDisabled(Brush(0));
    Style.NormalPadding=FMargin(12,0);Style.PressedPadding=FMargin(12,2,12,-2);
    Button->SetStyle(Style);
    Label->SetColorAndOpacity(FSlateColor(bSelected?FLinearColor(1.f,.91f,.69f):FLinearColor(.88f,.83f,.69f)));
}
void UTGFantasyMenuButton::SetTypographyScale(float Scale)
{
    FSlateFontInfo Info=Label->GetFont();Info.Size=34.f*Scale;Label->SetFont(Info);
}
void UTGFantasyMenuButton::Hovered(){if(Menu)Menu->Select(Index);}
void UTGFantasyMenuButton::Clicked(){if(Menu)Menu->Activate(Index);}
void UTGFantasyMenuButton::Pressed(){Label->SetRenderTranslation(FVector2D(0,1));UE_LOG(LogTemp,Display,TEXT("FANTASY_MENU: pressed=%d"),Index);}
void UTGFantasyMenuButton::Released(){Label->SetRenderTranslation(FVector2D::ZeroVector);}

UTGMainMenuWidget::UTGMainMenuWidget(const FObjectInitializer& ObjectInitializer):Super(ObjectInitializer)
{
    SetIsFocusable(true);
}
void UTGMainMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    MenuFont=NewObject<UFont>(this,TEXT("FF_MenuSerif_Font"));
    MenuFont->FontCacheType=EFontCacheType::Runtime;
    FTypefaceEntry Serif(TEXT("Regular"));
    Serif.Font=FFontData(LoadObject<UFontFace>(nullptr,TEXT("/Game/Intro/UI/FantasyMenu/FF_MenuSerif")));
    FCompositeFont& CompositeFont=MenuFont->GetMutableInternalCompositeFont();
    CompositeFont.DefaultTypeface.Fonts.Add(Serif);
    if(UFontFace* UkrainianFace=LoadObject<UFontFace>(nullptr,TEXT("/Game/Intro/UI/Fonts/FF_IntroRoboto")))
    {
        FTypefaceEntry Fallback(TEXT("Regular"));
        Fallback.Font=FFontData(UkrainianFace);
        CompositeFont.FallbackTypeface.Typeface.Fonts.Add(MoveTemp(Fallback));
    }
    Root=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("MenuRoot"));
    WidgetTree->RootWidget=Root;
    UClass* RowClass=LoadClass<UTGFantasyMenuButton>(nullptr,TEXT("/Game/Intro/UI/FantasyMenu/WBP_FantasyMenuButton.WBP_FantasyMenuButton_C"));
    for(int32 I=0;I<5;++I)
    {
        auto* Row=CreateWidget<UTGFantasyMenuButton>(GetOwningPlayer(),RowClass?RowClass:UTGFantasyMenuButton::StaticClass());
        Row->Configure(this,I,TGSettingsText::MainMenuCaption(I),MenuFont);
        Root->AddChildToCanvas(Row);Buttons.Add(Row);
    }
    for(int32 I=0;I<5;++I)
    {
        Buttons[I]->GetButton()->SetNavigationRuleExplicit(EUINavigation::Up,Buttons[(I+4)%5]->GetButton());
        Buttons[I]->GetButton()->SetNavigationRuleExplicit(EUINavigation::Down,Buttons[(I+1)%5]->GetButton());
    }
    Dialog=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("NoticePanel"));Root->AddChildToCanvas(Dialog);
    auto* Background=WidgetTree->ConstructWidget<UBorder>();Background->SetBrushColor(FLinearColor(.013f,.018f,.025f,.97f));
    auto* BGSlot=Dialog->AddChildToCanvas(Background);BGSlot->SetAnchors(FAnchors(0,0,1,1));BGSlot->SetOffsets(FMargin(0));
    DialogText=WidgetTree->ConstructWidget<UTextBlock>();DialogText->SetColorAndOpacity(FSlateColor(FLinearColor(.93f,.86f,.69f)));DialogText->SetAutoWrapText(true);
    Dialog->AddChildToCanvas(DialogText);
    BackButton=WidgetTree->ConstructWidget<UButton>();
    FButtonStyle BackStyle=Buttons[0]->GetButton()->GetStyle();BackButton->SetStyle(BackStyle);
    BackButton->OnClicked.AddDynamic(this,&ThisClass::CloseDialog);
    auto* BackText=WidgetTree->ConstructWidget<UTextBlock>();BackText->SetText(NSLOCTEXT("TheGameMenu","Back","НАЗАД"));BackText->SetFont(FSlateFontInfo(MenuFont,24.f));BackText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f,.9f,.68f)));BackButton->AddChild(BackText);
    Dialog->AddChildToCanvas(BackButton);Dialog->SetVisibility(ESlateVisibility::Collapsed);
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    UpdateLayout();
    UE_LOG(LogTemp,Display,TEXT("FANTASY_MENU: ready buttons=5 selected=0 font=%s class=%s"),*GetNameSafe(MenuFont),*GetClass()->GetPathName());
}
void UTGMainMenuWidget::UpdateLayout()
{
    const FVector2D Size=UWidgetLayoutLibrary::GetViewportSize(this);
    const float DPI=FMath::Max(.1f,UWidgetLayoutLibrary::GetViewportScale(this));
    if(Size==LastSize && FMath::IsNearlyEqual(DPI,LastDPI))return;
    LastSize=Size;LastDPI=DPI;
    const float Scale=FMath::Min(Size.X/1920.f,Size.Y/1080.f)/DPI;
    // Fit UI in the original illustration's upper-left negative space.
    // Never move, zoom or otherwise reframe the background to accommodate UI.
    constexpr float MenuWidth=280.f;
    constexpr float TypographyScale=MenuWidth/440.f;
    for(int32 I=0;I<Buttons.Num();++I)
    {
        auto* RowSlot=Cast<UCanvasPanelSlot>(Buttons[I]->Slot);
        RowSlot->SetPosition(FVector2D(24,70+I*70)*Scale);RowSlot->SetSize(FVector2D(MenuWidth,62)*Scale);
        Buttons[I]->SetTypographyScale(Scale*TypographyScale);
    }
    auto* DS=Cast<UCanvasPanelSlot>(Dialog->Slot);DS->SetPosition(FVector2D(24,70)*Scale);DS->SetSize(FVector2D(MenuWidth,260)*Scale);
    auto* TS=Cast<UCanvasPanelSlot>(DialogText->Slot);TS->SetPosition(FVector2D(18,20)*Scale);TS->SetSize(FVector2D(244,144)*Scale);DialogText->SetFont(FSlateFontInfo(MenuFont,18.f*Scale));
    auto* BS=Cast<UCanvasPanelSlot>(BackButton->Slot);BS->SetPosition(FVector2D(18,192)*Scale);BS->SetSize(FVector2D(244,54)*Scale);
    if(auto* Text=Cast<UTextBlock>(BackButton->GetContent()))Text->SetFont(FSlateFontInfo(MenuFont,18.f*Scale));
}
void UTGMainMenuWidget::NativeTick(const FGeometry& Geometry,float DeltaTime)
{
    Super::NativeTick(Geometry,DeltaTime);UpdateLayout();
    if(!bInitialFocus){bInitialFocus=true;FocusSelection();}
    if(!IsDialogOpen())for(int32 I=0;I<Buttons.Num();++I)if(Buttons[I]->GetButton()->HasKeyboardFocus() && I!=SelectedIndex)Select(I,false);
    TickReview(DeltaTime);
}

void UTGMainMenuWidget::NativeDestruct()
{
    if (SettingsMenu)
    {
        SettingsMenu->RemoveFromParent();
        SettingsMenu = nullptr;
    }
    Super::NativeDestruct();
}
void UTGMainMenuWidget::Select(int32 Index,bool bFocus)
{
    if(IsDialogOpen())return;
    SelectedIndex=(Index+5)%5;
    for(int32 I=0;I<Buttons.Num();++I)Buttons[I]->SetSelected(I==SelectedIndex);
    if(bFocus)FocusSelection();
    UE_LOG(LogTemp,Display,TEXT("FANTASY_MENU: selected=%d"),SelectedIndex);
}
void UTGMainMenuWidget::FocusSelection()
{
    if (SettingsMenu)
    {
        SettingsMenu->FocusControls();
        return;
    }
    if(bDialogOpen)BackButton->SetKeyboardFocus();else if(Buttons.IsValidIndex(SelectedIndex))Buttons[SelectedIndex]->GetButton()->SetKeyboardFocus();
}
void UTGMainMenuWidget::Activate(int32 Index)
{
    if (SettingsMenu) return;
    if(const auto* Saves=GetGameInstance()->GetSubsystem<UTGCampaignSaveSubsystem>();Saves && Saves->IsBusy())return;
    if(bDialogOpen){CloseDialog();return;}
    UE_LOG(LogTemp,Display,TEXT("FANTASY_MENU: action=%d"),Index);
    if(Index==0){if(auto* HUD=Cast<ATGIntroHUD>(GetOwningPlayer()->GetHUD()))HUD->Accept();}
    else if(Index==1)
    {
        auto* Saves=GetGameInstance()->GetSubsystem<UTGCampaignSaveSubsystem>();
        if(!Saves || !Saves->ContinueLatest()){ShowDialog(Index);if(Saves)DialogText->SetText(Saves->GetLastMessage());}
    }
    else if(Index==2)UTGSaveMenuLibrary::OpenSaveLoadMenu(GetOwningPlayer(),true);
    else if(Index==3)OpenSettings();
    else if(Index==4)UKismetSystemLibrary::QuitGame(this,GetOwningPlayer(),EQuitPreference::Quit,false);
    else ShowDialog(Index);
}
void UTGMainMenuWidget::ShowDialog(int32 Index)
{
    bDialogOpen=true;
    DialogText->SetText(Index==2?NSLOCTEXT("TheGameMenu","LoadNotice","ЗАВАНТАЖЕННЯ\n\nЗбережень поки немає."):NSLOCTEXT("TheGameMenu","ContinueNotice","ПРОДОВЖИТИ\n\nЗбережень поки немає."));
    for(auto Row:Buttons)Row->SetVisibility(ESlateVisibility::Collapsed);
    Dialog->SetVisibility(ESlateVisibility::SelfHitTestInvisible);FocusSelection();
}
void UTGMainMenuWidget::CloseDialog()
{
    bDialogOpen=false;Dialog->SetVisibility(ESlateVisibility::Collapsed);
    for(auto Row:Buttons)Row->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    FocusSelection();
}

void UTGMainMenuWidget::OpenSettings()
{
    Select(3, false);
    SettingsMenu = CreateWidget<UTGSettingsWidget>(GetOwningPlayer());
    if (!SettingsMenu || !SettingsMenu->AddToPlayerScreen(15001))
    {
        SettingsMenu = nullptr;
        return;
    }
    SettingsMenu->OnClosed.BindUObject(this, &ThisClass::CloseSettings);
    for (UTGFantasyMenuButton* Row : Buttons)
    {
        Row->SetVisibility(ESlateVisibility::Collapsed);
    }
    SettingsMenu->FocusControls();
}

void UTGMainMenuWidget::CloseSettings()
{
    if (SettingsMenu)
    {
        SettingsMenu->RemoveFromParent();
        SettingsMenu = nullptr;
    }
    for (UTGFantasyMenuButton* Row : Buttons)
    {
        Row->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    }
    FocusSelection();
}

bool UTGMainMenuWidget::HandleKey(FKey Key)
{
    if (SettingsMenu)
    {
        if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
        {
            CloseSettings();
        }
        return true;
    }
    if(Key==EKeys::Escape || Key==EKeys::Gamepad_FaceButton_Right){if(bDialogOpen)CloseDialog();return true;}
    if(Key==EKeys::Up || Key==EKeys::W || Key==EKeys::Gamepad_DPad_Up || Key==EKeys::Gamepad_LeftStick_Up){if(!bDialogOpen)Select(SelectedIndex-1);return true;}
    if(Key==EKeys::Down || Key==EKeys::S || Key==EKeys::Tab || Key==EKeys::Gamepad_DPad_Down || Key==EKeys::Gamepad_LeftStick_Down){if(!bDialogOpen)Select(SelectedIndex+1);return true;}
    if(Key==EKeys::Enter || Key==EKeys::SpaceBar || Key==EKeys::Gamepad_FaceButton_Bottom){Activate(SelectedIndex);return true;}
    return false;
}
FReply UTGMainMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(Event.IsRepeat() && (Event.GetKey()==EKeys::Enter || Event.GetKey()==EKeys::SpaceBar || Event.GetKey()==EKeys::Gamepad_FaceButton_Bottom))return FReply::Handled();
    if(HandleKey(Event.GetKey()))return FReply::Handled();
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}

// Opt-in tests route pointer and key events through Slate, including hit testing.
void UTGMainMenuWidget::TickReview(float DeltaTime)
{
    FString Mode;
    if(!FParse::Value(FCommandLine::Get(),TEXT("FantasyMenuTest="),Mode))return;
    ReviewTime+=DeltaTime;
    if(ReviewTime<2.f+ReviewStep)return;
    FString Directory=FPaths::ProjectSavedDir()/TEXT("FantasyMenu/Review");
    FParse::Value(FCommandLine::Get(),TEXT("FantasyMenuCaptureDir="),Directory);
    auto Capture=[&](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(Directory/FString(Name)+TEXT(".png"),true,false);};
    auto Check=[&](bool OK,const TCHAR* Name){bReviewPassed &= OK;UE_LOG(LogTemp,Display,TEXT("FANTASY_TEST: %s=%d selected=%d dialog=%d"),Name,OK,SelectedIndex,IsDialogOpen());};
    const bool Mouse=Mode==TEXT("Mouse");
    const bool Pad=Mode==TEXT("Gamepad");
    auto Key=[&](FKey Value){FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Value,FModifierKeysState(),0,false,0,0));FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Value,FModifierKeysState(),0,false,0,0));};
    auto Pointer=[&](UWidget* Target,int32 Action)
    {
        const FGeometry& G=Target->GetCachedGeometry();const FVector2D P=G.LocalToAbsolute(G.GetLocalSize()*.5f);
        // The external runner sends OS input between frames, outside Slate's widget tick.
        UE_LOG(LogTemp,Display,TEXT("FANTASY_POINTER: x=%.2f y=%.2f action=%d"),P.X,P.Y,Action);
    };
    auto Choose=[&](int32 I){if(Mouse)Pointer(Buttons[I]->GetButton(),0);else Key(Pad?EKeys::Gamepad_DPad_Down:EKeys::Down);};
    auto Click=[&](UButton* Target){if(Mouse){Pointer(Target,1);Pointer(Target,2);}else Key(Pad?EKeys::Gamepad_FaceButton_Bottom:EKeys::Enter);};
    auto Back=[&]()
    {
        if(Mouse)
        {
            UWidget* Target=SettingsMenu ? SettingsMenu->GetWidgetFromName(TEXT("CloseSettings")) : BackButton.Get();
            if (const auto* Saves = UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer()); Saves && Saves->GetMenu())
            {
                Target = Saves->GetMenu()->Btn_Close;
            }
            Pointer(Target,1);Pointer(Target,2);
        }
        else Key(Pad?EKeys::Gamepad_FaceButton_Right:EKeys::Escape);
    };
    if(Mode==TEXT("NewGame") && ReviewStep==1){++ReviewStep;Key(EKeys::Enter);return;}
    if(Mode==TEXT("NewGame") && ReviewStep>1)return;
    switch(ReviewStep++)
    {
    case 0:Check(SelectedIndex==0&&!bDialogOpen,TEXT("default_new_game"));Capture(TEXT("01_default"));break;
    case 1:Choose(1);if(!Mouse)Capture(TEXT("02_continue_selected"));break;
    case 2:Check(SelectedIndex==1,TEXT("continue_selected"));if(Mouse)Capture(TEXT("02_continue_selected"));Click(Buttons[1]->GetButton());break;
    case 3:Check(bDialogOpen,TEXT("continue_notice"));Capture(TEXT("03_continue_notice"));break;
    case 4:Back();break;
    case 5:Check(!bDialogOpen,TEXT("back"));Choose(2);break;
    case 6:Check(SelectedIndex==2,TEXT("load_selected"));Click(Buttons[2]->GetButton());break;
    case 7:
    {
        const auto* Saves = UTGSaveMenuLibrary::GetPresenter(GetOwningPlayer());
        Check(Saves && Saves->IsLoadOnly(), TEXT("load_menu"));
        Capture(TEXT("04_load_menu"));
        break;
    }
    case 8:Back();break;
    case 9:Choose(3);break;
    case 10:Check(SelectedIndex==3,TEXT("settings_selected"));if(Mouse)Pointer(Buttons[3]->GetButton(),1);else Click(Buttons[3]->GetButton());break;
    case 11:if(Mouse){Capture(TEXT("05_pressed"));}else{Check(SettingsMenu!=nullptr,TEXT("settings_open"));Capture(TEXT("05_settings"));}break;
    case 12:if(Mouse)Pointer(Buttons[3]->GetButton(),2);else Back();break;
    case 13:if(Mouse){Check(SettingsMenu!=nullptr,TEXT("settings_open"));Capture(TEXT("06_settings"));}else Choose(4);break;
    case 14:if(Mouse)Back();break;
    case 15:if(Mouse)Choose(4);break;
    case 16:Check(SelectedIndex==4&&!bDialogOpen,TEXT("quit_selected"));Capture(TEXT("07_quit_selected"));break;
    case 17:UE_LOG(LogTemp,Display,TEXT("FANTASY_TEST: %s mode=%s"),bReviewPassed?TEXT("PASS"):TEXT("FAIL"),*Mode);Click(Buttons[4]->GetButton());break;
    default:GetOwningPlayer()->ConsoleCommand(TEXT("quit"));break;
    }
}
