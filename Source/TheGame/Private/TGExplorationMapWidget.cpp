#include "TGExplorationMapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/NativeWidgetHost.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Textures/SlateShaderResource.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SLeafWidget.h"
#include "JRPGPrototype.h"
#include "TGExplorationHUDSubsystem.h"
#include "TGGuardedCrystal.h"
#include "TGRecruiter.h"

namespace
{
    const FVector2D MapSize(960.0, 600.0);
    constexpr double MinimapDiameterCm = 8500.0;
    constexpr double NorthUVPerCm = .000055;
    constexpr double FrameScale = 960.0 / 1465.0;
    constexpr double FrameSourceWidth = 1534.0;
    constexpr double FrameSourceHeight = 960.0;
    constexpr double FrameTopSlice = 195.0;
    constexpr double FrameBottomSlice = 875.0;
    constexpr double FrameExtraHeight = 600.0 / FrameScale - 773.0;
    const FVector2D WindowSize(FrameSourceWidth * FrameScale, (FrameSourceHeight + FrameExtraHeight) * FrameScale);
    const FVector2D MapOffset(35.0 * FrameScale, 147.0 * FrameScale);
    const FName CaveGuardian(TEXT("MT_Patrol_C"));

    bool IsMountainPass(const UWorld& World)
    {
        return UWorld::RemovePIEPrefix(World.GetMapName()) == TEXT("L_MountainTraverse_Blockout");
    }

    struct FPassLandmark
    {
        double East;
        double North;
        double U;
        double V;
    };

    // World centimetres and matching road positions in the supplied artwork, ordered by easting.
    constexpr FPassLandmark PassLandmarks[] = {
        {-9600.0, -4700.0, .170, .724}, // Camp_RecruitingOfficer
        { 1370.0, -2700.0, .515, .660}, // MT_Patrol_A
        { 5920.0,  4150.0, .684, .255}, // MT_Patrol_C, cave entrance
        { 7050.0, -4550.0, .726, .672}, // MT_Patrol_B
    };

    FVector2D ProjectPassUV(const FVector& World)
    {
        int32 Segment = 0;
        while (Segment < UE_ARRAY_COUNT(PassLandmarks) - 2 && World.Y > PassLandmarks[Segment + 1].East)
            ++Segment;
        const FPassLandmark& A = PassLandmarks[Segment];
        const FPassLandmark& B = PassLandmarks[Segment + 1];
        const double T = (World.Y - A.East) / (B.East - A.East);
        // Interpolate the vertical correction, with north always at the top.
        const double Correction = FMath::Lerp(A.V + A.North * NorthUVPerCm, B.V + B.North * NorthUVPerCm, T);
        return FVector2D(FMath::Lerp(A.U, B.U, T), Correction - World.X * NorthUVPerCm);
    }

    double HeroMapHeading(const APawn& Hero)
    {
        const FVector Velocity = Hero.GetVelocity();
        const FVector Heading = Velocity.SizeSquared2D() > FMath::Square(8.0)
            ? Velocity : Hero.GetActorForwardVector();
        return FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X));
    }

    UCanvasPanelSlot* Place(UCanvasPanel& Canvas, UWidget& Widget, FVector2D Position, FVector2D Size)
    {
        auto* Slot = Canvas.AddChildToCanvas(&Widget);
        Slot->SetPosition(Position);
        Slot->SetSize(Size);
        return Slot;
    }

    void Fill(UCanvasPanel& Canvas, UWidget& Widget)
    {
        auto* Slot = Canvas.AddChildToCanvas(&Widget);
        Slot->SetAnchors(FAnchors(0, 0, 1, 1));
        Slot->SetOffsets(FMargin(0));
    }

    FSlateBrush TextureBrush(UTexture* Texture, FVector2D Size)
    {
        FSlateBrush Brush;
        Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.ImageSize = Size;
        Brush.SetResourceObject(Texture);
        return Brush;
    }

    void AddFrame(UWidgetTree& Tree, UCanvasPanel& Window, UTexture2D* Texture)
    {
        // The opening is 1465 x 773 px in the original frame. Keep both end slices at the same
        // uniform scale as the width, and stretch only the straight side rails in between.
        const double SourceY[] = {0.0, FrameTopSlice, FrameBottomSlice, FrameSourceHeight};
        double Y = 0.0;
        for (int32 Slice = 0; Slice < 3; ++Slice)
        {
            const double Extra = Slice == 1 ? FrameExtraHeight : 0.0;
            const double Height = (SourceY[Slice + 1] - SourceY[Slice] + Extra) * FrameScale;
            auto* Image = Tree.ConstructWidget<UImage>();
            FSlateBrush Brush = TextureBrush(Texture, FVector2D(WindowSize.X, Height));
            Brush.SetUVRegion(FBox2D(FVector2D(0.0, SourceY[Slice] / FrameSourceHeight),
                FVector2D(1.0, SourceY[Slice + 1] / FrameSourceHeight)));
            Image->SetBrush(Brush);
            Image->SetVisibility(ESlateVisibility::HitTestInvisible);
            Place(Window, *Image, FVector2D(0.0, Y), FVector2D(WindowSize.X, Height));
            Y += Height;
        }
    }

    FVector2D IconSize(const UTexture2D* Texture, double Height)
    {
        const FIntPoint Source = Texture->GetImportedSize();
        const double Aspect = Source.X > 0 && Source.Y > 0
            ? static_cast<double>(Source.X) / Source.Y
            : static_cast<double>(Texture->GetSizeX()) / FMath::Max(1, Texture->GetSizeY());
        return FVector2D(Height * Aspect, Height);
    }
}

/** The background is sampled inside a circle, so Slate's rectangular clip never exposes its corners. */
class SMountainMinimap final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMountainMinimap) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&) {}

    void SetView(UTexture2D* Texture, FVector2D InCenter, FVector2D InSpan)
    {
        if (Brush.GetResourceObject() == Texture && Center.Equals(InCenter, UE_SMALL_NUMBER)
            && Span.Equals(InSpan, UE_SMALL_NUMBER)) return;
        Brush = TextureBrush(Texture, FVector2D(253.0));
        Center = InCenter;
        Span = InSpan;
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    void SetTerrain(UTexture2D* Texture)
    {
        SetView(Texture, Center, Span);
    }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(253.0); }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const FVector2D Mid = Geometry.GetLocalSize() * .5;
        const double Radius = FMath::Min(Mid.X, Mid.Y) - 3.0;
        if (Radius <= 0.0 || !Brush.GetResourceObject()) return Layer;

        const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush);
        const FSlateShaderResourceProxy* Resource = Handle.GetResourceProxy();
        if (!Resource) return Layer;

        constexpr int32 Segments = 96;
        TArray<FSlateVertex> Vertices;
        TArray<SlateIndex> Indices;
        Vertices.Reserve(Segments + 1);
        Indices.Reserve(Segments * 3);
        const auto& Transform = Geometry.GetAccumulatedRenderTransform();
        const FColor Tint = Style.GetColorAndOpacityTint().ToFColor(true);
        auto Vertex = [&](FVector2D Direction)
        {
            const FVector2D UV = Center + Direction * (Span * .5);
            const FVector2f TextureUV = FVector2f(Resource->StartUV) + FVector2f(UV) * FVector2f(Resource->SizeUV);
            return FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                Transform, FVector2f(Mid + Direction * Radius), TextureUV, Tint);
        };
        Vertices.Add(Vertex(FVector2D::ZeroVector));
        for (int32 Index = 0; Index < Segments; ++Index)
        {
            const double Angle = 2.0 * UE_DOUBLE_PI * Index / Segments;
            Vertices.Add(Vertex(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle))));
            Indices.Append({0, static_cast<SlateIndex>(Index + 1), static_cast<SlateIndex>((Index + 1) % Segments + 1)});
        }
        FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
        return Layer;
    }

private:
    FSlateBrush Brush;
    FVector2D Center = FVector2D::ZeroVector;
    FVector2D Span = FVector2D::UnitVector;
};

UTGExplorationMapWidget::UTGExplorationMapWidget(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    static const struct FMapAssets
    {
        ConstructorHelpers::FObjectFinder<UTexture2D> Glowing{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_PassGlowing")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Dark{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_PassDark")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Frame{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_BaroqueFrame")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Close{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_CloseSeal")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Camp{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_Camp")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Hero{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_HeroArrow")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Crystal{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_CrystalIntact")};
        ConstructorHelpers::FObjectFinder<UTexture2D> Broken{TEXT("/Game/UI/OpenWorld/Textures/T_OWMap_CrystalBroken")};
        ConstructorHelpers::FObjectFinder<UTexture2D> MiniCamp{TEXT("/Game/UI/OpenWorld/Textures/Minimap/T_OWMap_Camp")};
        ConstructorHelpers::FObjectFinder<UTexture2D> MiniHero{TEXT("/Game/UI/OpenWorld/Textures/Minimap/T_OWMap_HeroArrow")};
        ConstructorHelpers::FObjectFinder<UTexture2D> MiniCrystal{TEXT("/Game/UI/OpenWorld/Textures/Minimap/T_OWMap_CrystalIntact")};
        ConstructorHelpers::FObjectFinder<UTexture2D> MiniBroken{TEXT("/Game/UI/OpenWorld/Textures/Minimap/T_OWMap_CrystalBroken")};
        ConstructorHelpers::FObjectFinder<UFont> Font{TEXT("/Game/UI/QuestJournal/Fonts/F_QuestSerif")};
    } Assets;
    PassGlowing = Assets.Glowing.Object;
    PassDark = Assets.Dark.Object;
    FrameTexture = Assets.Frame.Object;
    CloseTexture = Assets.Close.Object;
    CampTexture = Assets.Camp.Object;
    HeroTexture = Assets.Hero.Object;
    CrystalIntact = Assets.Crystal.Object;
    CrystalBroken = Assets.Broken.Object;
    MiniCampTexture = Assets.MiniCamp.Succeeded() ? Assets.MiniCamp.Object : CampTexture;
    MiniHeroTexture = Assets.MiniHero.Succeeded() ? Assets.MiniHero.Object : HeroTexture;
    MiniCrystalIntact = Assets.MiniCrystal.Succeeded() ? Assets.MiniCrystal.Object : CrystalIntact;
    MiniCrystalBroken = Assets.MiniBroken.Succeeded() ? Assets.MiniBroken.Object : CrystalBroken;
    TitleFont = Assets.Font.Object;
}

void UTGExplorationMapWidget::AttachMinimap(UUserWidget& HUD, UButton& MapButton)
{
    UWorld* World = HUD.GetWorld();
    if (!World || !IsMountainPass(*World) || !HUD.GetOwningPlayer() || !HUD.WidgetTree) return;
    auto* Canvas = Cast<UCanvasPanel>(MapButton.GetParent());
    auto* Backdrop = HUD.WidgetTree->FindWidget(TEXT("MapBackdrop"));
    const auto* BackdropSlot = Backdrop ? Cast<UCanvasPanelSlot>(Backdrop->Slot) : nullptr;
    if (!Canvas || !BackdropSlot || Backdrop->GetParent() != Canvas) return;

    auto* Map = CreateWidget<UTGExplorationMapWidget>(&HUD, StaticClass(), TEXT("MountainMinimap"));
    if (!Map || !Map->PassGlowing) return;
    Map->InitializeMinimap();
    Map->SetVisibility(ESlateVisibility::HitTestInvisible);
    Map->SetRenderTransform(Backdrop->GetRenderTransform());
    Map->SetRenderTransformPivot(Backdrop->GetRenderTransformPivot());
    auto* MapSlot = Canvas->AddChildToCanvas(Map);
    MapSlot->SetLayout(BackdropSlot->GetLayout());
    MapSlot->SetZOrder(BackdropSlot->GetZOrder());
    Backdrop->SetVisibility(ESlateVisibility::Hidden);
}

void UTGExplorationMapWidget::InitializeMinimap()
{
    bMountainPass = true;
    auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Root;
    auto* Terrain = WidgetTree->ConstructWidget<UNativeWidgetHost>();
    MinimapArtwork = SNew(SMountainMinimap);
    Terrain->SetContent(MinimapArtwork.ToSharedRef());
    Fill(*Root, *Terrain);
    AddMarkers(*Root);
    RefreshMapState();
}

bool UTGExplorationMapWidget::InitializeMap()
{
    UWorld* World = GetWorld();
    APawn* Hero = GetOwningPlayerPawn();
    if (!World || !Hero || !WidgetTree || !FrameTexture || !CloseTexture || !HeroTexture) return false;
    bMountainPass = IsMountainPass(*World);
    if (bMountainPass)
    {
        if (!PassGlowing || !PassDark) return false;
    }
    else
    {
        FBox Bounds(ForceInit);
        for (TActorIterator<ATGRecruiter> It(World); It; ++It) Bounds += It->GetActorLocation();
        for (TActorIterator<ATGGuardedCrystal> It(World); It; ++It) Bounds += It->GetActorLocation();
        if (!CaptureTerrain(*World, *Hero, Bounds)) return false;
    }

    auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Root;

    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::Both);
    FullMapScaleSlot = Root->AddChildToCanvas(Scale);
    FullMapScaleSlot->SetAnchors(FAnchors(.016f, .025f, .760f, .975f));
    FullMapScaleSlot->SetOffsets(FMargin(0));
    if (const auto* Presenter = UTGExplorationHUDLibrary::GetPresenter(GetOwningPlayer()))
        if (const UUserWidget* HUD = Presenter->GetOpenWorldHUD())
        {
            const FName Controls[] = {TEXT("Btn_Spellbook"), TEXT("Btn_Quests"), TEXT("Btn_Map"), TEXT("Btn_Dig"), TEXT("MountainMinimap")};
            for (FName Control : Controls)
                if (UWidget* Widget = HUD->GetWidgetFromName(Control)) HudRailWidgets.Add(Widget);
        }
    auto* Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(WindowSize.X);
    Frame->SetHeightOverride(WindowSize.Y);
    auto* CenteredFrame = CastChecked<UScaleBoxSlot>(Scale->AddChild(Frame));
    CenteredFrame->SetHorizontalAlignment(HAlign_Center);
    CenteredFrame->SetVerticalAlignment(VAlign_Center);
    auto* Window = WidgetTree->ConstructWidget<UCanvasPanel>();
    Frame->AddChild(Window);

    auto* MapCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    MapCanvas->SetClipping(EWidgetClipping::ClipToBounds);
    Place(*Window, *MapCanvas, MapOffset, MapSize);
    MapImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MapTerrain"));
    MapImage->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (!bMountainPass) MapImage->SetBrush(TextureBrush(MapTexture, MapSize));
    Fill(*MapCanvas, *MapImage);
    AddMarkers(*MapCanvas);
    AddFrame(*WidgetTree, *Window, FrameTexture);

    auto* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MapTitle"));
    Title->SetText(bMountainPass ? NSLOCTEXT("ExplorationMap", "MountainPass", "Гірський перевал")
        : NSLOCTEXT("ExplorationMap", "LocalMap", "Карта місцевості"));
    FSlateFontInfo Font = Title->GetFont();
    if (TitleFont) Font = FSlateFontInfo(TitleFont, 38.0f);
    else Font.Size = 38.0f;
    Title->SetFont(Font);
    Title->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, .89f, .66f)));
    Title->SetShadowOffset(FVector2D(1.5, 2.5));
    Title->SetShadowColorAndOpacity(FLinearColor(.025f, .011f, .004f, .98f));
    Title->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(*Window, *Title, FVector2D(49.0, 30.0), FVector2D(665.0, 57.0));

    auto* Close = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_CloseMap"));
    Close->SetToolTipText(NSLOCTEXT("ExplorationMap", "Close", "Закрити карту (Esc)"));
    const FVector2D CloseSize = IconSize(CloseTexture, 64.0);
    FSlateBrush Normal = TextureBrush(CloseTexture, CloseSize);
    FSlateBrush Highlight = Normal;
    Highlight.TintColor = FSlateColor(FLinearColor(1.24f, 1.14f, 1.05f));
    FSlateBrush Pressed = Normal;
    Pressed.TintColor = FSlateColor(FLinearColor(.75f, .67f, .61f));
    FButtonStyle CloseStyle = Close->GetStyle();
    CloseStyle.SetNormal(Normal).SetHovered(Highlight).SetPressed(Pressed);
    CloseStyle.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    Close->SetStyle(CloseStyle);
    Place(*Window, *Close, FVector2D(WindowSize.X - CloseSize.X - 4.0, 9.0), CloseSize);

    RefreshMapState();
    UpdateMapView(MapSize);
    return true;
}

void UTGExplorationMapWidget::AddMarkers(UCanvasPanel& Canvas)
{
    const bool bMini = MinimapArtwork.IsValid();
    auto Add = [&](AActor& Actor, UTexture2D* Texture, const TCHAR* Prefix, int32 Index, double Height)
    {
        auto& Marker = Markers.AddDefaulted_GetRef();
        Marker.Landmark = &Actor;
        const FName Name(*FString::Printf(TEXT("%s_%d"), Prefix, Index));
        Marker.Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Marker.Image->SetBrushFromTexture(Texture);
        Marker.Image->SetVisibility(bMini ? ESlateVisibility::Hidden : ESlateVisibility::Visible);
        Marker.Slot = Place(Canvas, *Marker.Image, ProjectToMap(Actor.GetActorLocation()), IconSize(Texture, Height));
        Marker.Slot->SetAlignment(FVector2D(.5));
        return &Marker;
    };

    UTexture2D* CampArt = bMini ? MiniCampTexture.Get() : CampTexture.Get();
    UTexture2D* HeroArt = bMini ? MiniHeroTexture.Get() : HeroTexture.Get();
    UTexture2D* CrystalArt = bMini ? MiniCrystalIntact.Get() : CrystalIntact.Get();
    int32 CampIndex = 0;
    for (TActorIterator<ATGRecruiter> It(GetWorld()); It; ++It)
        if (CampArt)
            Add(**It, CampArt, TEXT("MapCamp"), ++CampIndex, bMini ? 44.0 : 50.0)
                ->Image->SetToolTipText(NSLOCTEXT("ExplorationMap", "Camp", "Табір"));

    TArray<ATGGuardedCrystal*> Crystals;
    for (TActorIterator<ATGGuardedCrystal> It(GetWorld()); It; ++It) Crystals.Add(*It);
    Crystals.Sort([](const ATGGuardedCrystal& A, const ATGGuardedCrystal& B) { return A.GuardianId.LexicalLess(B.GuardianId); });
    if (CrystalArt && CrystalBroken)
        for (int32 Index = 0; Index < Crystals.Num(); ++Index)
        {
            auto* Crystal = Crystals[Index];
            auto* Marker = Add(*Crystal, CrystalArt, TEXT("MapCrystal"), Index + 1, bMini ? 47.0 : 60.0);
            Marker->bCrystal = true;
            Marker->GuardianId = Crystal->GuardianId;
            Marker->Image->SetToolTipText(NSLOCTEXT("ExplorationMap", "CrystalObjectiveHint",
                "Кристал\nЗнищіть кристал, перемігши його охорону."));
            Crystal->OnShattered.AddUObject(this, &ThisClass::RefreshMapState);
        }

    if (!HeroArt) return;
    auto* Arrow = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MapHeroArrow"));
    Arrow->SetBrushFromTexture(HeroArt);
    Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
    Arrow->SetRenderTransformPivot(FVector2D(.5, .5));
    HeroMarker = Place(Canvas, *Arrow, FVector2D::ZeroVector, IconSize(HeroArt, bMini ? 48.0 : 55.0));
    HeroMarker->SetAlignment(FVector2D(.5, .5));
}

void UTGExplorationMapWidget::RefreshMapState()
{
    const auto* Campaign = GetGameInstance<UJRPGPrototypeGameInstance>();
    bool bDark = Campaign && Campaign->IsDefeated(CaveGuardian);
    for (auto& Marker : Markers)
    {
        if (!Marker.bCrystal) continue;
        const auto* Crystal = Cast<ATGGuardedCrystal>(Marker.Landmark.Get());
        const bool bCleared = Crystal ? Crystal->IsClearedOnMap() : Campaign && Campaign->IsDefeated(Marker.GuardianId);
        if (Marker.GuardianId == CaveGuardian) bDark = bCleared;
        if (bCleared == Marker.bCleared) continue;
        Marker.bCleared = bCleared;
        UTexture2D* Texture = MinimapArtwork
            ? (bCleared ? MiniCrystalBroken.Get() : MiniCrystalIntact.Get())
            : (bCleared ? CrystalBroken.Get() : CrystalIntact.Get());
        Marker.Image->SetBrushResourceObject(Texture);
        Marker.Image->SetToolTipText(bCleared
            ? NSLOCTEXT("ExplorationMap", "ClearedCrystalHint", "Кристал зруйновано.")
            : NSLOCTEXT("ExplorationMap", "CrystalObjectiveHint", "Кристал\nЗнищіть кристал, перемігши його охорону."));
    }

    if (!bMountainPass) return;
    UTexture2D* Background = bDark ? PassDark.Get() : PassGlowing.Get();
    if (DisplayedPassTexture == Background) return;
    DisplayedPassTexture = Background;
    if (MapImage) MapImage->SetBrushFromTexture(Background);
    if (MinimapArtwork) MinimapArtwork->SetTerrain(Background);
}

FVector2D UTGExplorationMapWidget::ProjectToMap(const FVector& WorldLocation) const
{
    if (bMountainPass) return ProjectPassUV(WorldLocation) * MapSize;
    const FVector Offset = WorldLocation - MapCenter;
    return MapSize * .5 + FVector2D(Offset.Y, -Offset.X) * (MapSize.X / MapWidth);
}

void UTGExplorationMapWidget::UpdateFullMapLayout(const FGeometry& ViewportGeometry)
{
    if (!FullMapScaleSlot) return;
    const double Width = ViewportGeometry.GetLocalSize().X;
    if (Width <= 0.0) return;

    double HudStart = Width;
    for (const auto& Control : HudRailWidgets)
    {
        const UWidget* Widget = Control.Get();
        if (!Widget || !Widget->IsVisible()) continue;
        const FGeometry& Geometry = Widget->GetCachedGeometry();
        if (Geometry.GetLocalSize().X <= 0.0) continue;
        const double Left = ViewportGeometry.AbsoluteToLocal(Geometry.GetRenderBoundingRect().GetTopLeft()).X;
        if (Left > Width * .5 && Left < HudStart) HudStart = Left;
    }
    if (HudStart == Width) return;

    FAnchors Anchors = FullMapScaleSlot->GetAnchors();
    const double Right = HudStart / Width - Anchors.Minimum.X;
    if (!FMath::IsNearlyEqual(Anchors.Maximum.X, Right, .0005))
    {
        // The same minimum inset on either side lets ScaleToFit split all spare width evenly.
        Anchors.Maximum.X = Right;
        FullMapScaleSlot->SetAnchors(Anchors);
    }
}

void UTGExplorationMapWidget::UpdateMapView(FVector2D ViewSize)
{
    const auto* Hero = GetOwningPlayerPawn();
    if (!Hero || !HeroMarker) return;
    HeroMarker->GetContent()->SetRenderTransformAngle(HeroMapHeading(*Hero));
    const FVector World = Hero->GetActorLocation();
    if (!MinimapArtwork)
    {
        const FVector2D Position = ProjectToMap(World);
        const FVector2D Inset = HeroMarker->GetSize() * .5;
        HeroMarker->SetPosition(FVector2D(FMath::Clamp(Position.X, Inset.X, MapSize.X - Inset.X),
            FMath::Clamp(Position.Y, Inset.Y, MapSize.Y - Inset.Y)));
        return;
    }

    const FVector2D Center = ViewSize * .5;
    const double Radius = FMath::Min(Center.X, Center.Y) - 3.0;
    if (Radius <= 0.0) return;
    const FVector2D UV = ProjectPassUV(World);
    const FVector EastHalf(0.0, MinimapDiameterCm * .5, 0.0);
    const FVector2D Span(ProjectPassUV(World + EastHalf).X - ProjectPassUV(World - EastHalf).X,
        MinimapDiameterCm * NorthUVPerCm);
    MinimapArtwork->SetView(DisplayedPassTexture, UV, Span);
    HeroMarker->SetPosition(Center);
    for (const auto& Marker : Markers)
    {
        const auto* Actor = Marker.Landmark.Get();
        if (!Actor)
        {
            Marker.Image->SetVisibility(ESlateVisibility::Hidden);
            continue;
        }
        const FVector2D Offset = (ProjectPassUV(Actor->GetActorLocation()) - UV) / Span * (2.0 * Radius);
        const double Available = FMath::Max(0.0, Radius - Marker.Slot->GetSize().Size() * .5);
        if (Offset.SizeSquared() > FMath::Square(Available))
        {
            Marker.Image->SetVisibility(ESlateVisibility::Hidden);
            continue;
        }
        Marker.Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        Marker.Slot->SetPosition(Center + Offset);
    }
}

bool UTGExplorationMapWidget::CaptureTerrain(UWorld& World, APawn& Hero, FBox Bounds)
{
    bool bHasNavigationBounds = false;
    for (TActorIterator<ANavMeshBoundsVolume> It(&World); It; ++It)
    {
        Bounds += It->GetComponentsBoundingBox(true);
        bHasNavigationBounds = true;
    }
    const FVector Origin = Hero.GetActorLocation();
    if (!bHasNavigationBounds)
    {
        const FVector Extent(2400, 2400, 600);
        Bounds += FBox(Origin - Extent, Origin + Extent);
    }
    Bounds += Origin;
    MapCenter = Bounds.GetCenter();
    const FVector Extent = Bounds.GetExtent();
    MapWidth = FMath::Max3(1200.0, 2.0 * Extent.Y, 2.0 * Extent.X * MapSize.X / MapSize.Y) * 1.12;

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.ObjectFlags = RF_Transient;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector CameraLocation(MapCenter.X, MapCenter.Y, Bounds.Max.Z + 28000.0);
    MapCapture = World.SpawnActor<ASceneCapture2D>(CameraLocation, FRotator(-90, 0, 0), SpawnParameters);
    if (!MapCapture) return false;

    MapTexture = NewObject<UTextureRenderTarget2D>(this);
    MapTexture->RenderTargetFormat = RTF_RGBA8;
    MapTexture->ClearColor = FLinearColor(.02f, .03f, .045f);
    MapTexture->InitAutoFormat(MapSize.X, MapSize.Y);
    auto* Capture = MapCapture->GetCaptureComponent2D();
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = MapWidth;
    Capture->CaptureSource = SCS_FinalColorLDR;
    Capture->TextureTarget = MapTexture;
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->ShowFlags.SetParticles(false);
    Capture->HideActorComponents(&Hero);
    Capture->PostProcessSettings.bOverride_AutoExposureBias = true;
    Capture->PostProcessSettings.AutoExposureBias = 1.0f;
    Capture->PostProcessBlendWeight = 1.0f;
    Capture->CaptureScene();
    return true;
}

void UTGExplorationMapWidget::NativeTick(const FGeometry& MyGeometry, float DeltaTime)
{
    Super::NativeTick(MyGeometry, DeltaTime);
    RefreshMapState();
    UpdateFullMapLayout(MyGeometry);
    UpdateMapView(MyGeometry.GetLocalSize());
}

void UTGExplorationMapWidget::NativeDestruct()
{
    for (const auto& Marker : Markers)
        if (auto* Crystal = Cast<ATGGuardedCrystal>(Marker.Landmark.Get()))
            Crystal->OnShattered.RemoveAll(this);
    if (IsValid(MapCapture)) MapCapture->Destroy();
    MapCapture = nullptr;
    Super::NativeDestruct();
}
