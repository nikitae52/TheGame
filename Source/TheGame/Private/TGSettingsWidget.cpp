#include "TGSettingsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "GenericPlatform/GenericApplication.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "TGSettingsText.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SWindow.h"

namespace
{
    const FVector2D WindowSize(960, 778);
    const FVector2D FrameOrigin(0, 42);
    const FVector2D FrameSize(960, 736);
    const FVector2D RowSize(904, 80);
    const FVector2D FieldSize(427, 56);
    const FLinearColor Gold(0.98f, 0.72f, 0.29f);
    const FLinearColor Paper(0.97f, 0.89f, 0.70f);
    const FLinearColor Muted(0.58f, 0.70f, 0.82f);
    const FLinearColor Panel(0.009f, 0.028f, 0.043f);
    const FLinearColor Highlight(0.040f, 0.111f, 0.177f);

    enum class ELabel : uint8
    {
        Title, WindowMode, Resolution, Quality, Volume, Language,
        Fullscreen, Borderless, Windowed, Low, Medium, High, Epic,
        Ukrainian, English, Apply, Reset, Back, DesktopResolution, Applied
    };

    TConstArrayView<FText> Labels()
    {
        static const FText Entries[] = {
            NSLOCTEXT("Settings", "Title", "Налаштування"),
            NSLOCTEXT("Settings", "WindowMode", "Режим вікна"),
            NSLOCTEXT("Settings", "Resolution", "Роздільна здатність"),
            NSLOCTEXT("Settings", "Quality", "Якість графіки"),
            NSLOCTEXT("Settings", "Volume", "Загальна гучність"),
            NSLOCTEXT("Settings", "Language", "Мова інтерфейсу"),
            NSLOCTEXT("Settings", "Fullscreen", "Повноекранний"),
            NSLOCTEXT("Settings", "Borderless", "Без рамок"),
            NSLOCTEXT("Settings", "Windowed", "Віконний"),
            NSLOCTEXT("Settings", "Low", "Низька"),
            NSLOCTEXT("Settings", "Medium", "Середня"),
            NSLOCTEXT("Settings", "High", "Висока"),
            NSLOCTEXT("Settings", "Epic", "Епічна"),
            NSLOCTEXT("Settings", "Ukrainian", "Українська"),
            NSLOCTEXT("Settings", "English", "English"),
            NSLOCTEXT("Settings", "Apply", "Застосувати"),
            NSLOCTEXT("Settings", "Reset", "Скинути"),
            NSLOCTEXT("Settings", "Back", "Назад"),
            NSLOCTEXT("Settings", "DesktopResolution", "Режим без рамок використовує роздільну здатність робочого столу."),
            NSLOCTEXT("Settings", "Applied", "Налаштування збережено."),
        };
        return Entries;
    }

    const FText& Text(ELabel Label)
    {
        return Labels()[static_cast<int32>(Label)];
    }

    TConstArrayView<FText> MenuCaptions()
    {
        static const FText Entries[] = {
            NSLOCTEXT("TheGameMenu", "NewGame", "НОВА ГРА"),
            NSLOCTEXT("TheGameMenu", "Continue", "ПРОДОВЖИТИ"),
            NSLOCTEXT("TheGameMenu", "LoadGame", "ЗАВАНТАЖИТИ"),
            NSLOCTEXT("TheGameMenu", "Settings", "НАЛАШТУВАННЯ"),
            NSLOCTEXT("TheGameMenu", "Quit", "ВИЙТИ"),
        };
        return Entries;
    }

    void Place(UCanvasPanel& Canvas, UWidget& Child, FVector2D Position, FVector2D Size)
    {
        auto* Slot = Canvas.AddChildToCanvas(&Child);
        Slot->SetPosition(Position);
        Slot->SetSize(Size);
    }

    void Fill(UCanvasPanel& Canvas, UWidget& Child, const FAnchors& Anchors = FAnchors(0, 0, 1, 1))
    {
        auto* Slot = Canvas.AddChildToCanvas(&Child);
        Slot->SetAnchors(Anchors);
        Slot->SetOffsets(FMargin(0));
    }

    FSlateBrush ArtBrush(UTexture2D* Texture, FVector2D Size, FMargin BoxMargin = FMargin(0))
    {
        FSlateBrush Brush;
        Brush.SetResourceObject(Texture);
        Brush.SetImageSize(Size);
        Brush.Margin = BoxMargin;
        Brush.DrawAs = BoxMargin == FMargin(0) ? ESlateBrushDrawType::Image : ESlateBrushDrawType::Box;
        return Brush;
    }

    void PlaceArt(UWidgetTree& Tree, UCanvasPanel& Canvas, const FSlateBrush& Brush,
        FVector2D Position, FVector2D Size, FName Name = NAME_None)
    {
        auto* Image = Tree.ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        Image->SetBrush(Brush);
        Place(Canvas, *Image, Position, Size);
    }

    void CenterIcon(UWidgetTree& Tree, UCanvasPanel& Canvas, UTexture2D* Texture,
        FVector2D Center, FVector2D Bounds, FName Name = NAME_None)
    {
        if (!Texture) return;
        const FVector2D ImportedSize(Texture->GetImportedSize());
        const double Scale = FMath::Min(Bounds.X / FMath::Max(1.0, ImportedSize.X),
            Bounds.Y / FMath::Max(1.0, ImportedSize.Y));
        const FVector2D Size = ImportedSize * Scale;
        PlaceArt(Tree, Canvas, ArtBrush(Texture, Size), Center - Size * .5, Size, Name);
    }

    FButtonStyle ButtonStyle(const FSlateBrush& Default)
    {
        FSlateBrush Hovered = Default;
        Hovered.TintColor = FSlateColor(FLinearColor(1.19f, 1.23f, 1.36f));
        FSlateBrush Pressed = Default;
        Pressed.TintColor = FSlateColor(FLinearColor(.75f, .77f, .83f));
        return FButtonStyle()
            .SetNormal(Default).SetHovered(Hovered).SetPressed(Pressed)
            .SetNormalPadding(FMargin(0))
            .SetPressedPadding(FMargin(0, 1, 0, -1));
    }
}

UTGSettingsWidget::UTGSettingsWidget(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    // These are shared with the pause menu, except the seven symbols specific to Settings.
    const TCHAR* Paths[] = {
        TEXT("/Game/Prototype/UI/MenuUI/Золота_рамка_вікна_на_зеленому_тлі-9"),
        TEXT("/Game/Prototype/UI/MenuUI/Порожня_золота_табличка_з_темно-синьої_шкіри-12"),
        TEXT("/Game/Prototype/UI/MenuUI/Синій_сапфір_у_золотій_оправі-1"),
        TEXT("/Game/Prototype/UI/MenuUI/Порожній_рядок_слота_збереження-2"),
        TEXT("/Game/Prototype/UI/MenuUI/Фон_неактивної_кнопки_завантаження-7"),
        TEXT("/Game/Prototype/UI/MenuUI/Порожня_синя_кнопка_із_золотим_кантом-5"),
        TEXT("/Game/Prototype/UI/MenuUI/Золота_горизонтальна_розділювальна_лінія-8"),
        TEXT("/Game/Prototype/UI/MenuUI/Тонкий_вертикальний_золотистий_роздільник-11"),
        TEXT("/Game/Prototype/UI/MenuUI/Золотий_чотиригранний_маркер_вибору-10"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_WindowMode"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_Resolution"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_Quality"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_Volume"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_Language"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_Dropdown"),
        TEXT("/Game/UI/Settings/Textures/T_Settings_Info"),
    };
    static_assert(UE_ARRAY_COUNT(Paths) == static_cast<int32>(EArt::Count));
    Artwork.Reserve(UE_ARRAY_COUNT(Paths));
    for (const TCHAR* Path : Paths)
    {
        Artwork.Add(ConstructorHelpers::FObjectFinder<UTexture2D>(Path).Object);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Leather(TEXT("/Game/Prototype/UI/Save/M_SaveMenuLeather"));
    static ConstructorHelpers::FObjectFinder<UFont> Font(TEXT("/Game/UI/QuestJournal/Fonts/F_QuestSerif"));
    LeatherMaterial = Leather.Object;
    TextFont = Font.Object;
}

FText TGSettingsText::Title()
{
    return Text(ELabel::Title);
}

FText TGSettingsText::MainMenuCaption(int32 Index)
{
    return MenuCaptions()[Index];
}

UTextBlock* UTGSettingsWidget::MakeText(const FText& Label, int32 Size, const FLinearColor& Color, FName Name)
{
    auto* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Block->SetText(Label);
    Block->SetFont(TextFont ? FSlateFontInfo(TextFont, Size, TEXT("Regular")) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size));
    Block->SetColorAndOpacity(FSlateColor(Color));
    Block->SetShadowOffset(FVector2D(1.25, 1.75));
    Block->SetShadowColorAndOpacity(FLinearColor(0.006f, 0.008f, 0.012f, 0.94f));
    Block->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Block;
}

void UTGSettingsWidget::BuildFrame(UCanvasPanel& Window)
{
    auto* Leather = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SettingsLeather"));
    Leather->SetVisibility(ESlateVisibility::HitTestInvisible);
    Leather->SetBrushFromMaterial(LeatherMaterial);
    if (auto* Surface = Leather->GetDynamicMaterial())
    {
        Surface->SetScalarParameterValue(TEXT("PanelWidth"), FrameSize.X);
        Surface->SetScalarParameterValue(TEXT("PanelHeight"), FrameSize.Y);
    }
    Place(Window, *Leather, FrameOrigin, FrameSize);
    PlaceArt(*WidgetTree, Window, ArtBrush(Texture(EArt::Frame), FrameSize, FMargin(.031f, .043f)),
        FrameOrigin, FrameSize, TEXT("SettingsFrame"));

    const FVector2D TitleSize(488, 80);
    PlaceArt(*WidgetTree, Window, ArtBrush(Texture(EArt::Title), TitleSize, FMargin(.080f, .499f)),
        FVector2D(236, 0), TitleSize, TEXT("SettingsHeader"));
    CenterIcon(*WidgetTree, Window, Texture(EArt::Sapphire), FVector2D(246, 42), FVector2D(44, 44));
    CenterIcon(*WidgetTree, Window, Texture(EArt::Sapphire), FVector2D(714, 42), FVector2D(44, 44));
    auto* Title = MakeText(Text(ELabel::Title), 43, Paper, TEXT("SettingsTitle"));
    Title->SetJustification(ETextJustify::Center);
    Place(Window, *Title, FVector2D(275, 4), FVector2D(410, 66));

    const FVector2D DividerSize(904, 4);
    const auto Divider = ArtBrush(Texture(EArt::HorizontalDivider), DividerSize);
    PlaceArt(*WidgetTree, Window, Divider, FVector2D(28, 354), DividerSize);
    PlaceArt(*WidgetTree, Window, Divider, FVector2D(28, 648), DividerSize);
}

void UTGSettingsWidget::AddRow(UCanvasPanel& Window, float Top, const FText& Label, EArt Icon, UWidget& Control)
{
    auto* Row = WidgetTree->ConstructWidget<UCanvasPanel>();
    Place(Window, *Row, FVector2D(28, Top), RowSize);
    PlaceArt(*WidgetTree, *Row, ArtBrush(Texture(EArt::Row), RowSize, FMargin(.023f, .18f)),
        FVector2D::ZeroVector, RowSize);
    CenterIcon(*WidgetTree, *Row, Texture(Icon), FVector2D(55, 40), FVector2D(48, 45));
    Place(*Row, *MakeText(Label, 27, Paper), FVector2D(116, 18), FVector2D(306, 46));
    const FVector2D LineSize(2, 50);
    PlaceArt(*WidgetTree, *Row, ArtBrush(Texture(EArt::VerticalDivider), LineSize), FVector2D(436, 15), LineSize);
    Place(*Row, Control, FVector2D(465, 12), FieldSize);
    if (Control.IsA<UComboBoxString>())
    {
        CenterIcon(*WidgetTree, *Row, Texture(EArt::Arrow), FVector2D(863, 40), FVector2D(23, 16));
    }
}

UComboBoxString* UTGSettingsWidget::MakeCombo(FName Name)
{
    auto* Combo = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), Name);
    FComboBoxStyle Style = Combo->GetWidgetStyle();
    const auto Field = ArtBrush(Texture(EArt::Field), FieldSize, FMargin(.030f, .21f));
    Style.ComboButtonStyle.SetButtonStyle(ButtonStyle(Field))
        .SetMenuBorderBrush(ArtBrush(Texture(EArt::Field), FVector2D(427, 160), FMargin(.030f, .20f)))
        .SetMenuBorderPadding(FMargin(10, 9));
    Style.SetMenuRowPadding(FMargin(10, 5));
    Combo->SetWidgetStyle(Style);
    FTableRowStyle Items = Combo->GetItemStyle();
    Items.SetEvenRowBackgroundBrush(FSlateColorBrush(Panel))
        .SetOddRowBackgroundBrush(FSlateColorBrush(Panel))
        .SetEvenRowBackgroundHoveredBrush(FSlateColorBrush(Highlight))
        .SetOddRowBackgroundHoveredBrush(FSlateColorBrush(Highlight))
        .SetActiveBrush(FSlateColorBrush(Highlight))
        .SetActiveHoveredBrush(FSlateColorBrush(Highlight))
        .SetInactiveBrush(FSlateColorBrush(Highlight))
        .SetInactiveHoveredBrush(FSlateColorBrush(Highlight));
    Combo->SetItemStyle(Items);
    Combo->SetContentPadding(FMargin(25, 2, 43, 2));
    Combo->SetHasDownArrow(false);
    Combo->SetMaxListHeight(232);
    Combo->SetEnableGamepadNavigationMode(true);
    Combo->OnGenerateWidgetEvent.BindDynamic(this, &ThisClass::MakeOptionWidget);
    return Combo;
}

UWidget* UTGSettingsWidget::MakeOptionWidget(FString Option)
{
    return MakeText(OptionLabels.FindRef(Option), 29, Paper);
}

UWidget* UTGSettingsWidget::BuildVolumeControl()
{
    auto* Control = WidgetTree->ConstructWidget<UCanvasPanel>();
    constexpr double SliderWidth = 322;
    const FVector2D KnobSize(28, 30);

    VolumeFill = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("SettingsVolumeFill"));
    FProgressBarStyle Track;
    Track.SetBackgroundImage(FSlateColorBrush(FLinearColor(.29f, .255f, .192f)));
    Track.SetFillImage(FSlateColorBrush(Gold));
    VolumeFill->SetWidgetStyle(Track);
    VolumeFill->SetFillColorAndOpacity(FLinearColor::White);
    VolumeFill->SetBorderPadding(FVector2D::ZeroVector);
    VolumeFill->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(*Control, *VolumeFill, FVector2D(KnobSize.X * .5, 26), FVector2D(SliderWidth - KnobSize.X, 4));

    Volume = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("MasterVolume"));
    Volume->SetMinValue(0);
    Volume->SetMaxValue(100);
    Volume->SetStepSize(1);
    Volume->SetIndentHandle(false);
    const FSlateBrush NormalKnob = ArtBrush(Texture(EArt::VolumeKnob), KnobSize);
    auto HoveredKnob = NormalKnob;
    HoveredKnob.TintColor = FSlateColor(FLinearColor(1.18f, 1.18f, 1.18f));
    FSliderStyle Slider;
    Slider.SetNormalBarImage(FSlateNoResource()).SetHoveredBarImage(FSlateNoResource())
        .SetNormalThumbImage(NormalKnob).SetHoveredThumbImage(HoveredKnob);
    Volume->SetWidgetStyle(Slider);
    Volume->OnValueChanged.AddDynamic(this, &ThisClass::UpdateVolume);
    Place(*Control, *Volume, FVector2D::ZeroVector, FVector2D(SliderWidth, FieldSize.Y));

    VolumeText = MakeText(FText::GetEmpty(), 28, Paper, TEXT("SettingsVolumePercent"));
    VolumeText->SetJustification(ETextJustify::Right);
    Place(*Control, *VolumeText, FVector2D(327, 6), FVector2D(91, 44));
    return Control;
}

void UTGSettingsWidget::DiscoverResolutions()
{
    const FTGSettingsValues Defaults;
    const FIntPoint Candidates[] = {{1280, 720}, {1600, 900}, Defaults.Resolution, {2560, 1440}};
    TArray<FIntPoint> Supported;
    const bool bKnowsModes = UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
    FDisplayMetrics Metrics{};
    FDisplayMetrics::RebuildDisplayMetrics(Metrics);
    const FMonitorInfo* Monitor = Metrics.MonitorInfo.FindByPredicate([](const FMonitorInfo& Info) { return Info.bIsPrimary; });
    if (const UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
    {
        if (const auto Window = Viewport->GetWindow())
        {
            const FVector2D Center = Window->GetRectInScreen().GetCenter();
            if (const FMonitorInfo* Active = Metrics.MonitorInfo.FindByPredicate([&Center](const FMonitorInfo& Info)
                {
                    const auto& Rect = Info.DisplayRect;
                    return Center.X >= Rect.Left && Center.X < Rect.Right && Center.Y >= Rect.Top && Center.Y < Rect.Bottom;
                }))
            {
                Monitor = Active;
            }
        }
    }
    const int32 Width = Monitor ? FMath::Max(Monitor->NativeWidth, Monitor->MaxResolution.X) : Metrics.PrimaryDisplayWidth;
    const int32 Height = Monitor ? FMath::Max(Monitor->NativeHeight, Monitor->MaxResolution.Y) : Metrics.PrimaryDisplayHeight;
    for (const FIntPoint& Candidate : Candidates)
    {
        const bool bFitsDisplay = Width <= 0 || Height <= 0 || (Candidate.X <= Width && Candidate.Y <= Height);
        if (Candidate == Defaults.Resolution || (bFitsDisplay && (!bKnowsModes || Supported.Contains(Candidate))))
        {
            Resolutions.Add(Candidate);
        }
    }
}

void UTGSettingsWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);
    auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Root;
    auto* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>();
    Blur->SetBlurStrength(5.0f);
    Blur->SetVisibility(ESlateVisibility::HitTestInvisible);
    Fill(*Root, *Blur);
    auto* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(FLinearColor(0.003f, 0.007f, 0.013f, 0.68f));
    Fill(*Root, *Shade);

    auto* Fit = WidgetTree->ConstructWidget<UScaleBox>();
    Fit->SetStretch(EStretch::ScaleToFit);
    Fill(*Root, *Fit, FAnchors(.055f, .055f, .945f, .945f));
    auto* Size = WidgetTree->ConstructWidget<USizeBox>();
    Size->SetWidthOverride(WindowSize.X);
    Size->SetHeightOverride(WindowSize.Y);
    auto* Centered = CastChecked<UScaleBoxSlot>(Fit->AddChild(Size));
    Centered->SetHorizontalAlignment(HAlign_Center);
    Centered->SetVerticalAlignment(VAlign_Center);
    auto* Window = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettingsWindow"));
    Size->SetContent(Window);
    BuildFrame(*Window);

    WindowMode = MakeCombo(TEXT("WindowMode"));
    Resolution = MakeCombo(TEXT("Resolution"));
    Quality = MakeCombo(TEXT("GraphicsQuality"));
    Language = MakeCombo(TEXT("Language"));
    auto AddOption = [this](UComboBoxString& Combo, ELabel Label)
    {
        const FText& Caption = Text(Label);
        const FString Id = FTextInspector::GetKey(Caption).GetValue();
        OptionLabels.Add(Id, Caption);
        Combo.AddOption(Id);
    };
    for (ELabel Mode : {ELabel::Fullscreen, ELabel::Borderless, ELabel::Windowed})
    {
        AddOption(*WindowMode, Mode);
    }
    for (ELabel Level : {ELabel::Low, ELabel::Medium, ELabel::High, ELabel::Epic})
    {
        AddOption(*Quality, Level);
    }
    AddOption(*Language, ELabel::Ukrainian);
    AddOption(*Language, ELabel::English);
    DiscoverResolutions();
    for (const FIntPoint& Dimensions : Resolutions)
    {
        const FString Id = FString::Printf(TEXT("%dx%d"), Dimensions.X, Dimensions.Y);
        const auto& NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
        OptionLabels.Add(Id, FText::Format(NSLOCTEXT("Settings", "Dimensions", "{0} × {1}"),
            FText::AsNumber(Dimensions.X, &NoGrouping), FText::AsNumber(Dimensions.Y, &NoGrouping)));
        Resolution->AddOption(Id);
    }
    AddRow(*Window, 119, Text(ELabel::WindowMode), EArt::WindowMode, *WindowMode);
    AddRow(*Window, 211, Text(ELabel::Resolution), EArt::Resolution, *Resolution);

    ResolutionHelp = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettingsResolutionHelp"));
    ResolutionHelp->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(*Window, *ResolutionHelp, FVector2D(57, 303), FVector2D(850, 41));
    CenterIcon(*WidgetTree, *ResolutionHelp, Texture(EArt::Info), FVector2D(18, 19), FVector2D(32, 32));
    auto* ResolutionHint = MakeText(Text(ELabel::DesktopResolution), 20, Muted, TEXT("SettingsResolutionHint"));
    auto HintFont = ResolutionHint->GetFont();
    HintFont.SkewAmount = .18f;
    ResolutionHint->SetFont(HintFont);
    ResolutionHint->SetAutoWrapText(true);
    Place(*ResolutionHelp, *ResolutionHint, FVector2D(47, 2), FVector2D(810, 39));
    WindowMode->OnSelectionChanged.AddDynamic(this, &ThisClass::UpdateWindowMode);
    AddRow(*Window, 373, Text(ELabel::Quality), EArt::Quality, *Quality);
    AddRow(*Window, 457, Text(ELabel::Volume), EArt::Volume, *BuildVolumeControl());
    AddRow(*Window, 541, Text(ELabel::Language), EArt::Language, *Language);

    const FVector2D ButtonSize(288, 64);
    const FButtonStyle ActionStyle = ButtonStyle(ArtBrush(Texture(EArt::Action), ButtonSize, FMargin(.056f, .24f)));
    auto AddAction = [this, Window, &ActionStyle, ButtonSize](FName Name, ELabel Label, float Left)
    {
        auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        Button->SetStyle(ActionStyle);
        auto* Caption = MakeText(Text(Label), 32, Paper);
        Caption->SetJustification(ETextJustify::Center);
        Button->SetContent(Caption);
        Place(*Window, *Button, FVector2D(Left, 675), ButtonSize);
        return Button;
    };
    AddAction(TEXT("ApplySettings"), ELabel::Apply, 28)->OnClicked.AddDynamic(this, &ThisClass::Apply);
    AddAction(TEXT("ResetSettings"), ELabel::Reset, 336)->OnClicked.AddDynamic(this, &ThisClass::Reset);
    AddAction(TEXT("CloseSettings"), ELabel::Back, 644)->OnClicked.AddDynamic(this, &ThisClass::Close);
    StatusText = MakeText(FText::GetEmpty(), 18, Gold, TEXT("SettingsStatus"));
    StatusText->SetJustification(ETextJustify::Center);
    Place(*Window, *StatusText, FVector2D(248, 741), FVector2D(464, 28));
    StatusText->SetVisibility(ESlateVisibility::Hidden);

    const auto* Settings = UTGGameUserSettings::Get();
    RefreshControls(Settings ? Settings->GetValues() : FTGSettingsValues{});
}

void UTGSettingsWidget::RefreshControls(const FTGSettingsValues& Values)
{
    WindowMode->SetSelectedIndex(static_cast<int32>(Values.WindowMode));
    const int32 Index = Resolutions.IndexOfByKey(Values.Resolution);
    Resolution->SetSelectedIndex(Index != INDEX_NONE ? Index : Resolutions.IndexOfByKey(FTGSettingsValues{}.Resolution));
    Quality->SetSelectedIndex(Values.Quality);
    Language->SetSelectedIndex(Values.Culture == TEXT("en") ? 1 : 0);
    Volume->SetValue(Values.Volume);
    UpdateVolume(Values.Volume);
    UpdateWindowMode({}, ESelectInfo::Direct);
}

void UTGSettingsWidget::UpdateWindowMode(FString, ESelectInfo::Type)
{
    ResolutionHelp->SetVisibility(WindowMode->GetSelectedIndex() == EWindowMode::WindowedFullscreen
        ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

void UTGSettingsWidget::UpdateVolume(float Value)
{
    const float Normalized = FMath::RoundToInt(Value) / 100.0f;
    VolumeFill->SetPercent(Normalized);
    VolumeText->SetText(FText::AsPercent(Normalized));
}

void UTGSettingsWidget::Apply()
{
    auto* Settings = UTGGameUserSettings::Get();
    if (!Settings)
    {
        return;
    }
    FTGSettingsValues Values;
    Values.WindowMode = EWindowMode::ConvertIntToWindowMode(WindowMode->GetSelectedIndex());
    if (const int32 Index = Resolution->GetSelectedIndex(); Resolutions.IsValidIndex(Index))
    {
        Values.Resolution = Resolutions[Index];
    }
    Values.Quality = FMath::Clamp(Quality->GetSelectedIndex(), 0, 3);
    Values.Volume = FMath::RoundToInt(Volume->GetValue());
    Values.Culture = Language->GetSelectedIndex() == 1 ? TEXT("en") : TEXT("uk");
    Settings->ApplyValues(Values, GetWorld());
    StatusText->SetText(Text(ELabel::Applied));
    StatusText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGSettingsWidget::Reset()
{
    RefreshControls(FTGSettingsValues{});
    StatusText->SetVisibility(ESlateVisibility::Hidden);
}

void UTGSettingsWidget::FocusControls()
{
    WindowMode->SetUserFocus(GetOwningPlayer());
}

void UTGSettingsWidget::Close()
{
    OnClosed.ExecuteIfBound();
}

FReply UTGSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::F6)
    {
        Close();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
