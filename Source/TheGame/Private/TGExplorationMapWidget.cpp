#include "TGExplorationMapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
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
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "TGGuardedCrystal.h"
#include "TGRecruiter.h"
#include "Widgets/SLeafWidget.h"

namespace
{
    const FVector2D MapSize(960, 600);
    const FVector2D WindowSize(1000, 704);
    const FVector PassCenter(400, -1400, 0);
    constexpr double PassWidth = 24600;
    constexpr float HeroMarkerSize = 48.f;
    const FLinearColor Gold(.82f, .60f, .31f);
    const FLinearColor TextColor(.84f, .87f, .91f);
    const FLinearColor WaypointColor(.44f, .69f, .77f);
    const FLinearColor CaveColor(.61f, .49f, .77f);
    const FLinearColor HeroColor(1.f, .78f, .34f);
    const FLinearColor CampColor(.38f, .86f, .76f);
    const FLinearColor CrystalColor(.8f, .47f, 1.f);
    const FLinearColor ClearedColor(.58f, .64f, .70f);

    FVector2D ProjectMapPoint(FVector World, FVector Center, double Width)
    {
        const FVector Offset = World - Center;
        return MapSize * .5 + FVector2D(Offset.Y, -Offset.X) * (MapSize.X / Width);
    }

    FVector2D PassPoint(FVector2D WorldMetres)
    {
        return ProjectMapPoint(FVector(WorldMetres.X * 100, WorldMetres.Y * 100, 0), PassCenter, PassWidth);
    }

    // The open-air trails follow LevelReferences/build_terrain.py, with the cave entrance and drop
    // aligned to the placed level in build_mountain_sites.py.
    const FVector2D MainTrail[] = {
        {-40,-91}, {-43,-75}, {-36,-63}, {-24,-56}, {-9,-51}, {8,-51}, {23,-41}, {35,-32},
        {47,-26}, {44,-15}, {35,-4}, {18,-5}, {-3,2}, {-27,10}, {-43,12}, {-53,24}, {-62,39},
        {-60,52}, {-44,67}, {-25,74}, {-7,71}, {15,65}, {30,57}, {41.5,59.2}
    };
    const FVector2D CampTrail[] = {{-47,-96}, {-40,-91}, {-25,-94}, {-16,-99}, {-7,-98}, {2,-101}, {9,-106}};
    const FVector2D CaveTrail[] = {{41.5,59.2}, {50,62}, {63,67}, {69,63}, {72,57}, {73,50.7}};
    const FVector2D ReturnTrail[] = {{73,50.7}, {73,46.3}, {68,38}, {65,30}, {54,23}, {48,13}, {46,4}, {35,-4}};
    const FVector2D ForestStands[] = {
        {-56,-78}, {-30,-75}, {-43,-45}, {20,-57}, {33,-21}, {-19,-2}, {-43,22},
        {-69,30}, {-56,85}, {-12,88}, {14,80}, {22,35}, {66,27}
    };

#include "TGMountainPassContours.inl"

    TArray<FVector2f> TraceTrail(TConstArrayView<FVector2D> Waypoints)
    {
        TArray<FVector2f> Path;
        for (int32 Index = 0; Index < Waypoints.Num() - 1; ++Index)
        {
            const FVector2D Start = Waypoints[Index];
            const FVector2D End = Waypoints[Index + 1];
            const FVector2D Before = Waypoints[FMath::Max(0, Index - 1)];
            const FVector2D After = Waypoints[FMath::Min(Index + 2, Waypoints.Num() - 1)];
            for (int32 Step = 0; Step < 8; ++Step)
                Path.Emplace(PassPoint(FMath::CubicInterp(Start, (End - Before) * .5,
                    End, (After - Start) * .5, Step / 8.0)));
        }
        Path.Emplace(PassPoint(Waypoints.Last()));
        return Path;
    }

    const TArray<FVector2f>& MainTrailPath()
    {
        static const TArray<FVector2f> Path = TraceTrail(MainTrail);
        return Path;
    }

    FVector2D NearestPointOnMainTrail(FVector2D Position)
    {
        const auto& Path = MainTrailPath();
        const FVector2f Point(Position);
        FVector2f Nearest = Path[0];
        float DistanceSquared = FVector2f::DistSquared(Point, Nearest);
        for (int32 Index = 1; Index < Path.Num(); ++Index)
        {
            const FVector2f Candidate = FMath::ClosestPointOnSegment2D(Point, Path[Index - 1], Path[Index]);
            const float CandidateDistance = FVector2f::DistSquared(Point, Candidate);
            if (CandidateDistance < DistanceSquared)
            {
                Nearest = Candidate;
                DistanceSquared = CandidateDistance;
            }
        }
        return FVector2D(Nearest);
    }

    class SMountainPassSchematic final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMountainPassSchematic) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&)
        {
            Contours.Reserve(ReliefContours.Num());
            for (const auto& Contour : ReliefContours)
            {
                auto& Projected = Contours.AddDefaulted_GetRef();
                Projected.Reserve(Contour.Num());
                for (const FVector2D Point : Contour)
                    Projected.Emplace(PassPoint(Point));
            }
        }

        virtual FVector2D ComputeDesiredSize(float) const override { return MapSize; }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const auto Paint = Geometry.ToPaintGeometry();
            FSlateDrawElement::MakeBox(Out, Layer, Paint, FCoreStyle::Get().GetBrush("WhiteBrush"),
                ESlateDrawEffect::None, FLinearColor(.010f, .023f, .034f));
            auto Line = [&](TArray<FVector2f> Points, FLinearColor Color, float Width, int32 Offset)
            {
                FSlateDrawElement::MakeLines(Out, Layer + Offset, Paint, MoveTemp(Points),
                    ESlateDrawEffect::None, Color, true, Width);
            };
            const FLinearColor GridColor(.022f, .041f, .054f);
            for (float X = 0; X <= MapSize.X; X += 48)
                Line({{X, 0}, {X, float(MapSize.Y)}}, GridColor, 1.f, 1);
            for (float Y = 12; Y < MapSize.Y; Y += 48)
                Line({{0, Y}, {float(MapSize.X), Y}}, GridColor, 1.f, 1);

            const FLinearColor ReliefColor(.049f, .083f, .098f);
            for (const auto& Contour : Contours)
                Line(Contour, ReliefColor, 1.f, 2);
            const FLinearColor ForestColor(.065f, .16f, .15f);
            for (const FVector2D Stand : ForestStands)
            {
                const FVector2f Center(PassPoint(Stand));
                const FVector2f Trees[] = {Center, Center + FVector2f(-10, 6), Center + FVector2f(10, 4)};
                for (const FVector2f Tree : Trees)
                {
                    Line({Tree + FVector2f(-5, 4), Tree + FVector2f(0, -6), Tree + FVector2f(5, 4)},
                        ForestColor, 1.5f, 2);
                    Line({Tree + FVector2f(-5, 4), Tree + FVector2f(5, 4)}, ForestColor, 1.f, 2);
                    Line({Tree + FVector2f(0, 4), Tree + FVector2f(0, 8)}, ForestColor, 1.5f, 2);
                }
            }

            const FLinearColor TrailOutline(.039f, .031f, .026f);
            Line(MainTrailPath(), TrailOutline, 9.f, 3);
            Line(MainTrailPath(), Gold, 4.f, 4);
            Line(Camp, WaypointColor, 2.5f, 4);
            Line(Return, WaypointColor, 2.5f, 4);
            FSlateDrawElement::MakeDashedLines(Out, Layer + 4, Paint, TArray<FVector2f>(Cave),
                ESlateDrawEffect::None, CaveColor, 3.5f, 7.f);

            const FVector2f Drop(PassPoint({73,46.3}));
            Line({Drop + FVector2f(8,-4), Drop, Drop + FVector2f(8,4)}, WaypointColor, 2.f, 5);
            const FVector2f ScaleStart(28, 563);
            const FVector2f ScaleEnd = ScaleStart + FVector2f(2500.f * MapSize.X / PassWidth, 0);
            Line({ScaleStart - FVector2f(0,4), ScaleStart, ScaleEnd, ScaleEnd - FVector2f(0,4)},
                FLinearColor(.24f, .37f, .46f), 1.5f, 3);
            return Layer + 5;
        }

    private:
        const TArray<FVector2f> Camp = TraceTrail(CampTrail);
        const TArray<FVector2f> Cave = TraceTrail(CaveTrail);
        const TArray<FVector2f> Return = TraceTrail(ReturnTrail);
        TArray<TArray<FVector2f>> Contours;
    };

    void FillIcon(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry,
        TConstArrayView<FVector2f> Points, const TArray<SlateIndex>& Triangles, FLinearColor Color)
    {
        TArray<FSlateVertex> Vertices;
        Vertices.Reserve(Points.Num());
        for (const FVector2f Point : Points)
            Vertices.Add(FSlateVertex::Make(Geometry.GetAccumulatedRenderTransform(), Point,
                FVector2f(.5f, .5f), Color.ToFColor(true)));
        const auto Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
        FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Triangles, nullptr, 0, 0);
    }

    class SMapHeroArrow final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMapHeroArrow) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(HeroMarkerSize); }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            static const FSlateRoundedBoxBrush Backplate(FLinearColor(.018f, .031f, .043f, .94f),
                FLinearColor(.45f, .36f, .20f), 1.4f);
            const auto Inset = Geometry.ToPaintGeometry(FVector2f(39, 39), FSlateLayoutTransform(FVector2f(4.5f, 4.5f)));
            FSlateDrawElement::MakeBox(Out, Layer, Inset, &Backplate, ESlateDrawEffect::None, Backplate.GetTint(Style));

            // Rotating the widget around (24,24) keeps the indicator centred on the pawn.
            const FVector2f Arrow[] = {{24,7}, {37,37}, {24,30}, {11,37}};
            FillIcon(Out, Layer + 1, Geometry, Arrow, {0,1,2, 0,2,3}, HeroColor);
            FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(),
                TArray<FVector2f>{Arrow[0], Arrow[1], Arrow[2], Arrow[3], Arrow[0]},
                ESlateDrawEffect::None, FLinearColor(1.f, .93f, .70f), true, 1.6f);
            return Layer + 2;
        }
    };

    class SMapCrystalIcon final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMapCrystalIcon) : _Shattered(false) {}
            SLATE_ARGUMENT(bool, Shattered)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args) { bShattered = Args._Shattered; }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(46, 46); }

        virtual void OnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            SLeafWidget::OnMouseEnter(Geometry, Event);
            Invalidate(EInvalidateWidgetReason::Paint);
        }

        virtual void OnMouseLeave(const FPointerEvent& Event) override
        {
            SLeafWidget::OnMouseLeave(Event);
            Invalidate(EInvalidateWidgetReason::Paint);
        }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            static const FSlateRoundedBoxBrush Backplate(FLinearColor(.030f, .018f, .054f, .93f),
                FLinearColor(.29f, .18f, .42f), 1.25f);
            const FLinearColor Fill = bShattered ? ClearedColor * .50f : CrystalColor * .66f;
            const FLinearColor Highlight = bShattered ? ClearedColor : FLinearColor(.91f, .69f, 1.f);
            const FLinearColor Edge = IsHovered() ? FLinearColor::White : Highlight;
            const auto Inset = Geometry.ToPaintGeometry(FVector2f(38, 38), FSlateLayoutTransform(FVector2f(4.f, 4.f)));
            FSlateDrawElement::MakeBox(Out, Layer, Inset, &Backplate, ESlateDrawEffect::None, Backplate.GetTint(Style));
            const FVector2f Gem[] = {{23,6}, {34,17}, {32,28}, {23,40}, {14,28}, {12,17}};
            FillIcon(Out, Layer + 1, Geometry, Gem, {0,1,2, 0,2,3, 0,3,4, 0,4,5}, Fill.CopyWithNewOpacity(1.f));
            const auto Paint = Geometry.ToPaintGeometry();
            FSlateDrawElement::MakeLines(Out, Layer + 2, Paint,
                TArray<FVector2f>{Gem[0], Gem[1], Gem[2], Gem[3], Gem[4], Gem[5], Gem[0]},
                ESlateDrawEffect::None, Edge, true, IsHovered() ? 2.6f : 1.6f);
            FSlateDrawElement::MakeLines(Out, Layer + 2, Paint,
                TArray<FVector2f>{Gem[0], {20,19}, Gem[3]}, ESlateDrawEffect::None, Highlight, true, 1.3f);
            FSlateDrawElement::MakeLines(Out, Layer + 2, Paint,
                TArray<FVector2f>{Gem[5], {20,19}, Gem[1]}, ESlateDrawEffect::None, Highlight, true, 1.3f);
            return Layer + 2;
        }

    private:
        bool bShattered = false;
    };

    UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size)
    {
        auto* Slot = Canvas->AddChildToCanvas(Widget);
        Slot->SetPosition(Position);
        Slot->SetSize(Size);
        return Slot;
    }

    UTextBlock* MakeText(UWidgetTree* Tree, FText Text, int32 Size, FLinearColor Color, bool bOutlined = false)
    {
        auto* Label = Tree->ConstructWidget<UTextBlock>();
        Label->SetText(Text);
        Label->SetColorAndOpacity(FSlateColor(Color));
        Label->SetVisibility(ESlateVisibility::HitTestInvisible);
        FSlateFontInfo Font = Label->GetFont();
        Font.Size = Size;
        if (bOutlined)
        {
            Font.OutlineSettings.OutlineSize = 2;
            Font.OutlineSettings.OutlineColor = FLinearColor(.012f, .018f, .028f);
        }
        Label->SetFont(Font);
        return Label;
    }

    UCanvasPanelSlot* AddMarker(UWidgetTree* Tree, UCanvasPanel* Canvas, FText Symbol, FLinearColor Color,
        FVector2D Position)
    {
        auto* Marker = MakeText(Tree, Symbol, 23, Color, true);
        Marker->SetJustification(ETextJustify::Center);
        auto* Slot = Place(Canvas, Marker, Position, FVector2D(36, 30));
        Slot->SetAlignment(FVector2D(.5, .5));
        return Slot;
    }
}

bool UTGExplorationMapWidget::InitializeMap()
{
    UWorld* World = GetWorld();
    APawn* Hero = GetOwningPlayerPawn();
    if (!World || !Hero || !WidgetTree) return false;
    const bool bMountainPass = UWorld::RemovePIEPrefix(World->GetMapName()) == TEXT("L_MountainTraverse_Blockout");

    TArray<ATGRecruiter*> Camps;
    TArray<ATGGuardedCrystal*> Crystals;
    FBox Bounds(ForceInit);
    for (TActorIterator<ATGRecruiter> It(World); It; ++It)
    {
        Camps.Add(*It);
        Bounds += It->GetActorLocation();
    }
    for (TActorIterator<ATGGuardedCrystal> It(World); It; ++It)
    {
        Crystals.Add(*It);
        Bounds += It->GetActorLocation();
    }

    if (bMountainPass)
    {
        MapCenter = PassCenter;
        MapWidth = PassWidth;
    }
    else if (!CaptureTerrain(*World, *Hero, Bounds))
        return false;

    auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Root;
    auto* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor(.008f, .012f, .02f, .78f));
    Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* BackdropSlot = Root->AddChildToCanvas(Backdrop);
    BackdropSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    BackdropSlot->SetOffsets(FMargin(0));

    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    auto* ScaleSlot = Root->AddChildToCanvas(Scale);
    ScaleSlot->SetAnchors(FAnchors(.055f, .04f, .945f, .96f));
    ScaleSlot->SetOffsets(FMargin(0));
    auto* Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(WindowSize.X);
    Frame->SetHeightOverride(WindowSize.Y);
    auto* CenteredFrame = CastChecked<UScaleBoxSlot>(Scale->AddChild(Frame));
    CenteredFrame->SetHorizontalAlignment(HAlign_Center);
    CenteredFrame->SetVerticalAlignment(VAlign_Center);
    auto* Window = WidgetTree->ConstructWidget<UCanvasPanel>();
    Frame->AddChild(Window);
    auto* FrameEdge = WidgetTree->ConstructWidget<UBorder>();
    FrameEdge->SetBrushColor(Gold);
    Place(Window, FrameEdge, FVector2D::ZeroVector, WindowSize);
    auto* FrameFill = WidgetTree->ConstructWidget<UBorder>();
    FrameFill->SetBrushColor(FLinearColor(.020f, .028f, .045f));
    Place(Window, FrameFill, FVector2D(1, 1), WindowSize - FVector2D(2, 2));

    const FText Title = bMountainPass ? NSLOCTEXT("ExplorationMap", "MountainPass", "Гірський перевал")
        : NSLOCTEXT("ExplorationMap", "LocalMap", "Карта місцевості");
    Place(Window, MakeText(WidgetTree, Title, 25, TextColor), FVector2D(20, 13), FVector2D(600, 38));

    auto* Close = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_CloseMap"));
    Close->SetToolTipText(NSLOCTEXT("ExplorationMap", "Close", "Закрити карту (Esc)"));
    Close->SetBackgroundColor(FLinearColor(.19f, .24f, .33f));
    Close->AddChild(MakeText(WidgetTree, FText::FromString(TEXT("×")), 20, TextColor));
    Place(Window, Close, FVector2D(940, 11), FVector2D(40, 34));

    auto* MapCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    MapCanvas->SetClipping(EWidgetClipping::ClipToBounds);
    Place(Window, MapCanvas, FVector2D(20, 54), MapSize);
    if (bMountainPass)
    {
        auto* Schematic = WidgetTree->ConstructWidget<UNativeWidgetHost>(UNativeWidgetHost::StaticClass(), TEXT("MountainPassSchematic"));
        Schematic->SetContent(SNew(SMountainPassSchematic));
        Schematic->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(MapCanvas, Schematic, FVector2D::ZeroVector, MapSize);
        auto Label = [this, MapCanvas](FText Text, FVector2D Position, float Width, int32 Size, FLinearColor Color)
        {
            Place(MapCanvas, MakeText(WidgetTree, Text, Size, Color, true), Position, FVector2D(Width, 26));
        };
        Label(NSLOCTEXT("ExplorationMap", "Cave", "Печера"), PassPoint({63,67}) + FVector2D(18,-15), 90, 14, CaveColor);
        Label(NSLOCTEXT("ExplorationMap", "Camp", "Табір"), PassPoint({-47,-96}) + FVector2D(-20,16), 100, 14, CampColor);
        Label(NSLOCTEXT("ExplorationMap", "Scale25M", "25 м"), FVector2D(28, 567), 65, 12, TextColor);
    }
    else
    {
        auto* Image = WidgetTree->ConstructWidget<UImage>();
        FSlateBrush Brush;
        Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.ImageSize = MapSize;
        Brush.SetResourceObject(MapTexture);
        Image->SetBrush(Brush);
        Place(MapCanvas, Image, FVector2D::ZeroVector, MapSize);
    }

    const FText HeroSymbol = FText::FromString(TEXT("↑"));
    const FText CampSymbol = FText::FromString(TEXT("■"));
    const FText CrystalSymbol = FText::FromString(TEXT("◆"));
    static const FName FirstPatrol(TEXT("MT_Patrol_A"));
    static const FName SecondPatrol(TEXT("MT_Patrol_B"));
    bool bIntact = false;
    bool bCleared = false;
    for (const auto* Camp : Camps)
        AddMarker(WidgetTree, MapCanvas, CampSymbol, CampColor, ProjectToMap(Camp->GetActorLocation()));
    for (int32 Index = 0; Index < Crystals.Num(); ++Index)
    {
        const auto* Crystal = Crystals[Index];
        bIntact |= !Crystal->bShattered;
        bCleared |= Crystal->bShattered;
        const FName MarkerName(*FString::Printf(TEXT("MapCrystal_%d"), Index + 1));
        auto* Marker = WidgetTree->ConstructWidget<UNativeWidgetHost>(UNativeWidgetHost::StaticClass(), MarkerName);
        Marker->SetContent(SNew(SMapCrystalIcon).Shattered(Crystal->bShattered));
        Marker->SetVisibility(ESlateVisibility::Visible);
        Marker->SetToolTipText(Crystal->bShattered
            ? NSLOCTEXT("ExplorationMap", "ClearedCrystalHint", "Кристал зруйновано.")
            : NSLOCTEXT("ExplorationMap", "CrystalObjectiveHint", "Кристал\nЗнищіть кристал, перемігши його охорону."));
        FVector2D MarkerPosition = ProjectToMap(Crystal->GetActorLocation());
        if (bMountainPass && (Crystal->GuardianId == FirstPatrol || Crystal->GuardianId == SecondPatrol))
            MarkerPosition = NearestPointOnMainTrail(MarkerPosition);
        auto* CrystalSlot = Place(MapCanvas, Marker, MarkerPosition, FVector2D(46, 46));
        CrystalSlot->SetAlignment(FVector2D(.5, .5));
    }
    auto* HeroArrow = WidgetTree->ConstructWidget<UNativeWidgetHost>(UNativeWidgetHost::StaticClass(), TEXT("MapHeroArrow"));
    HeroArrow->SetContent(SNew(SMapHeroArrow));
    HeroArrow->SetVisibility(ESlateVisibility::HitTestInvisible);
    HeroArrow->SetRenderTransformPivot(FVector2D(.5, .5));
    HeroMarker = Place(MapCanvas, HeroArrow, FVector2D::ZeroVector, FVector2D(HeroMarkerSize));
    HeroMarker->SetAlignment(FVector2D(.5, .5));
    UpdateHeroPosition();

    double LegendX = 20;
    auto LegendEntry = [&](FText Symbol, FText Label, FLinearColor Color, double Width)
    {
        Place(Window, MakeText(WidgetTree, Symbol, 16, Color), FVector2D(LegendX, 673), FVector2D(22, 22));
        Place(Window, MakeText(WidgetTree, Label, 14, TextColor), FVector2D(LegendX + 25, 674), FVector2D(Width - 25, 22));
        LegendX += Width;
    };
    LegendEntry(HeroSymbol, NSLOCTEXT("ExplorationMap", "Hero", "Ви"), HeroColor, 80);
    if (!Camps.IsEmpty()) LegendEntry(CampSymbol, NSLOCTEXT("ExplorationMap", "Camp", "Табір"), CampColor, 108);
    if (bIntact) LegendEntry(CrystalSymbol, NSLOCTEXT("ExplorationMap", "Crystal", "Кристал"), CrystalColor, 132);
    if (bCleared) LegendEntry(CrystalSymbol, NSLOCTEXT("ExplorationMap", "Cleared", "Зруйнований кристал"), ClearedColor, 225);

    return true;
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

FVector2D UTGExplorationMapWidget::ProjectToMap(const FVector& WorldLocation) const
{
    return ProjectMapPoint(WorldLocation, MapCenter, MapWidth);
}

void UTGExplorationMapWidget::UpdateHeroPosition()
{
    if (const auto* Hero = GetOwningPlayerPawn(); Hero && HeroMarker)
    {
        const FVector2D Position = ProjectToMap(Hero->GetActorLocation());
        const double MarkerRadius = HeroMarkerSize * .5;
        HeroMarker->SetPosition(FVector2D(FMath::Clamp(Position.X, MarkerRadius, MapSize.X - MarkerRadius),
            FMath::Clamp(Position.Y, MarkerRadius, MapSize.Y - MarkerRadius)));
        const FVector Velocity = Hero->GetVelocity();
        const FVector Heading = Velocity.SizeSquared2D() > FMath::Square(8.0)
            ? Velocity : Hero->GetActorForwardVector();
        // The map projects +X upward and +Y to the right, just like clockwise arrow rotation.
        HeroMarker->GetContent()->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)));
    }
}

void UTGExplorationMapWidget::NativeTick(const FGeometry& MyGeometry, float DeltaTime)
{
    Super::NativeTick(MyGeometry, DeltaTime);
    UpdateHeroPosition();
}

void UTGExplorationMapWidget::NativeDestruct()
{
    if (IsValid(MapCapture)) MapCapture->Destroy();
    MapCapture = nullptr;
    Super::NativeDestruct();
}
