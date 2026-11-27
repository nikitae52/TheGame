#include "TGIntroPromptWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "UObject/ConstructorHelpers.h"

UTGIntroPromptWidget::UTGIntroPromptWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    static ConstructorHelpers::FObjectFinder<UFont> Face(TEXT("/Game/Intro/UI/Fonts/FF_IntroRoboto_Font"));
    PromptFont=Face.Object;
    SetIsFocusable(false);
}

void UTGIntroPromptWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    UCanvasPanel* Root=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("PromptRoot"));
    WidgetTree->RootWidget=Root;
    PromptText=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("IntroPromptText"));
    PromptText->SetText(NSLOCTEXT("TheGameIntro","PressAnyButtonEnglish","Натисніть будь-яку клавішу, щоб продовжити"));
    FSlateFontInfo Font(PromptFont,static_cast<float>(FontSize));
    Font.OutlineSettings.OutlineSize=1;
    Font.OutlineSettings.OutlineColor=FLinearColor(.012f,.018f,.026f,.65f);
    PromptText->SetFont(Font);
    PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(.88f,.82f,.67f,1)));
    PromptText->SetShadowOffset(FVector2D(0,1));
    PromptText->SetShadowColorAndOpacity(FLinearColor(0,0,0,.45f));
    PromptText->SetJustification(ETextJustify::Center);
    PromptText->SetAutoWrapText(false);
    UCanvasPanelSlot* PromptSlot=Root->AddChildToCanvas(PromptText);
    PromptSlot->SetAnchors(FAnchors(.5f,.935f));
    PromptSlot->SetAlignment(FVector2D(.5f,.5f));
    PromptSlot->SetPosition(FVector2D::ZeroVector);
    PromptSlot->SetAutoSize(true);
    SetVisibility(ESlateVisibility::HitTestInvisible);
    UE_LOG(LogTemp,Display,TEXT("INTRO_UI: UMG TextBlock class=%s font=%s size=%d dpi=%.3f render_scale=1"),
        *GetClass()->GetPathName(),*GetNameSafe(PromptFont),FontSize,UWidgetLayoutLibrary::GetViewportScale(this));
}

void UTGIntroPromptWidget::SetPromptState(float Time,float FadeOpacity,bool bVisible)
{
    SetVisibility(bVisible?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
    // Opacity only: no ScaleBox, render transform, retainer texture or glyph enlargement.
    SetRenderOpacity((.88f+.10f*FMath::Sin(Time*1.2f))*(1-FadeOpacity));
}

void UTGIntroPromptWidget::ConfigureMenu()
{
    PromptText->SetText(NSLOCTEXT("TheGameIntro","MainMenuEnglish","ГОЛОВНЕ МЕНЮ"));
    UCanvasPanelSlot* TitleSlot=Cast<UCanvasPanelSlot>(PromptText->Slot);
    TitleSlot->SetAnchors(FAnchors(.78f,.32f));
    TitleSlot->SetPosition(FVector2D(0,-55));
    UCanvasPanel* Root=Cast<UCanvasPanel>(WidgetTree->RootWidget);
    auto AddLabel=[&](const FName Name,const FText& Text,float Y,int32 Size)
    {
        UTextBlock* Label=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);
        Label->SetText(Text);
        Label->SetFont(FSlateFontInfo(PromptFont,static_cast<float>(Size)));
        Label->SetColorAndOpacity(FSlateColor(FLinearColor(.88f,.82f,.67f,1)));
        Label->SetShadowOffset(FVector2D(0,1));
        Label->SetShadowColorAndOpacity(FLinearColor(0,0,0,.8f));
        Label->SetJustification(ETextJustify::Center);
        UCanvasPanelSlot* Slot=Root->AddChildToCanvas(Label);
        Slot->SetAnchors(FAnchors(.78f,.32f));
        Slot->SetAlignment(FVector2D(.5f,.5f));
        Slot->SetPosition(FVector2D(0,Y));
        Slot->SetAutoSize(true);
    };
    AddLabel(TEXT("NewGameLabel"),NSLOCTEXT("TheGameIntro","NewGameEnglish","Нова гра · Enter / A"),0,24);
    AddLabel(TEXT("QuitGameLabel"),NSLOCTEXT("TheGameIntro","QuitGameEnglish","Вийти з гри · Esc / B"),35,20);
}
