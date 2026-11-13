#include "Battle/TGBattleEditorLibrary.h"
#include "Battle/TGBattleScenario.h"

#if WITH_EDITOR
#include "Battle/TGBattlePlanningLibrary.h"
#include "Battle/TGBattleSetup.h"
#include "TGHexGridManager.h"
#include "TGUnit.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElementTypes.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/AppStyle.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace TGBattleEditor
{
    const FLinearColor AllyColor(.18f, .68f, 1.f);
    const FLinearColor EnemyColor(1.f, .28f, .2f);
    const FLinearColor Gold(1.f, .76f, .28f);
    TWeakPtr<SWindow> OpenWindow;
    class SConstructor;
    TWeakPtr<SConstructor> OpenPanel;
    FText Txt(const FString& Text) { return FText::FromString(Text); }

    ATGHexGridManager* FindGrid()
    {
        if (!GEditor || !GEditor->GetEditorWorldContext().World()) return nullptr;
        ATGHexGridManager* Grid = nullptr;
        for (TActorIterator<ATGHexGridManager> It(GEditor->GetEditorWorldContext().World()); It; ++It)
        {
            if (Grid) return nullptr;
            Grid = *It;
        }
        return Grid;
    }

    /** Uses the actual level's tile centers and corners, not an unrelated rectangular grid. */
    class SHexBoard : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SHexBoard) {}
            SLATE_ARGUMENT(TFunction<UTGBattleScenario*()>, GetScenario)
            SLATE_ARGUMENT(TFunction<const TArray<FTGBattlePlacementEntry>&()>, GetPlan)
            SLATE_ARGUMENT(TFunction<FName()>, GetSelected)
            SLATE_ARGUMENT(TFunction<void(FTGBattleHex)>, OnHexClicked)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            GetScenario = Args._GetScenario; GetPlan = Args._GetPlan;
            GetSelected = Args._GetSelected; OnHexClicked = Args._OnHexClicked;
            SetToolTipText(Txt(TEXT("Select a squad, then click a hex. Blue/red outlines show automatic deployment zones.")));
        }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(600, 580); }

        void Bounds(ATGHexGridManager* Grid, FVector2D& Min, FVector2D& Max) const
        {
            Min = FVector2D(DBL_MAX, DBL_MAX); Max = FVector2D(-DBL_MAX, -DBL_MAX);
            for (const auto& Tile : Grid->HexGridData)
            {
                Min.X = FMath::Min(Min.X, Tile.WorldLocation.X); Min.Y = FMath::Min(Min.Y, -Tile.WorldLocation.Y);
                Max.X = FMath::Max(Max.X, Tile.WorldLocation.X); Max.Y = FMath::Max(Max.Y, -Tile.WorldLocation.Y);
            }
            const double Pad = Grid->HexSize * Grid->GetActorScale3D().GetAbsMax() * 1.2;
            Min -= FVector2D(Pad); Max += FVector2D(Pad);
        }
        FVector2D Project(FVector World, FVector2D Size, FVector2D Min, FVector2D Max) const
        {
            const double Scale = FMath::Min(Size.X / FMath::Max(1., Max.X - Min.X), Size.Y / FMath::Max(1., Max.Y - Min.Y));
            return (FVector2D(World.X, -World.Y) - (Min + Max) * .5) * Scale + Size * .5;
        }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle&, bool) const override
        {
            auto* Grid = FindGrid(); auto* Scenario = GetScenario();
            if (!Grid || !Scenario || Grid->HexGridData.IsEmpty())
            {
                FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(), Txt(TEXT("Open an arena with exactly one TG Hex Grid Manager.")),
                    FAppStyle::GetFontStyle("NormalFont"), ESlateDrawEffect::None, FLinearColor::White);
                return Layer;
            }
            FVector2D Min, Max; Bounds(Grid, Min, Max);
            const FVector2D Size = G.GetLocalSize();
            const auto AllyZone = UTGBattlePlanningLibrary::GetStartZone(Grid, Scenario->Battle, 0);
            const auto EnemyZone = UTGBattlePlanningLibrary::GetStartZone(Grid, Scenario->Battle, 1);
            const double Scale = FMath::Min(Size.X / (Max.X - Min.X), Size.Y / (Max.Y - Min.Y));
            const double Radius = Grid->HexSize * Scale * Grid->GetActorScale3D().GetAbsMax();
            const auto Font = FAppStyle::GetFontStyle(Radius > 19 ? "SmallFont" : "TinyText");
            for (const auto& Tile : Grid->HexGridData)
            {
                const FTGBattleHex Hex(Tile.Q, Tile.R);
                const bool bProtected = UTGBattlePlanningLibrary::IsProtectedStartHex(Grid, Scenario->Battle, Tile.Q, Tile.R);
                const bool bWalkable = Tile.bIsWalkable || (Tile.bIsRandomObstacle && bProtected);
                FLinearColor Color = bWalkable ? FLinearColor(.3f, .36f, .43f) : FLinearColor(.16f, .16f, .17f);
                if (bWalkable && AllyZone.Contains(Hex)) Color = AllyColor * .7f;
                if (bWalkable && EnemyZone.Contains(Hex)) Color = EnemyColor * .7f;
                const auto* Entry = GetPlan().FindByPredicate([&](const auto& P) { return P.Hex == Hex; });
                const bool bSelected = Entry && Entry->Squad.SquadId == GetSelected();
                if (Entry) Color = bSelected ? Gold : Entry->TeamId == 0 ? AllyColor : EnemyColor;
                TArray<FVector2D> Points;
                for (int32 C = 0; C < 7; ++C)
                {
                    FVector Corner;
                    if (Tile.CornerPoints.Num() == 6) Corner = Tile.CornerPoints[C % 6];
                    else
                    {
                        const double Angle = FMath::DegreesToRadians(60. * (C % 6) + 30.);
                        Corner = Tile.WorldLocation + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * Grid->HexSize;
                    }
                    Points.Add(Project(Corner, Size, Min, Max));
                }
                FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, bSelected ? 3.f : Entry ? 2.f : 1.f);
                const FVector2D Center = Project(Tile.WorldLocation, Size, Min, Max);
                FString Label = FString::Printf(TEXT("%d,%d"), Tile.Q, Tile.R);
                if (Entry) Label = FString::Printf(TEXT("%s\nx%d"), *Entry->Squad.UnitId.ToString().Replace(TEXT("Human_"), TEXT("")), Entry->Squad.Count);
                if (!bWalkable) Label = TEXT("X");
                const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
                const FVector2D TextSize = Measure->Measure(Label, Font);
                FSlateDrawElement::MakeText(Out, Layer + 2, G.ToPaintGeometry(FVector2D(1), FSlateLayoutTransform(Center - TextSize * .5)),
                    Txt(Label), Font, ESlateDrawEffect::None, Entry ? FLinearColor::White : Color);
            }
            return Layer + 2;
        }
        virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
        {
            auto* Grid = FindGrid();
            if (E.GetEffectingButton() != EKeys::LeftMouseButton || !Grid || Grid->HexGridData.IsEmpty()) return FReply::Unhandled();
            FVector2D Min, Max; Bounds(Grid, Min, Max);
            const FVector2D Mouse = G.AbsoluteToLocal(E.GetScreenSpacePosition());
            const double Scale = FMath::Min(G.GetLocalSize().X / (Max.X - Min.X), G.GetLocalSize().Y / (Max.Y - Min.Y));
            const FHexTileData* Best = nullptr; double Dist = DBL_MAX;
            for (const auto& Tile : Grid->HexGridData)
            {
                const double D = FVector2D::DistSquared(Mouse, Project(Tile.WorldLocation, G.GetLocalSize(), Min, Max));
                if (D < Dist) { Dist = D; Best = &Tile; }
            }
            if (Best && Dist <= FMath::Square(Grid->HexSize * Scale * Grid->GetActorScale3D().GetAbsMax()))
                OnHexClicked(FTGBattleHex(Best->Q, Best->R));
            return FReply::Handled();
        }
    private:
        TFunction<UTGBattleScenario*()> GetScenario;
        TFunction<const TArray<FTGBattlePlacementEntry>&()> GetPlan;
        TFunction<FName()> GetSelected;
        TFunction<void(FTGBattleHex)> OnHexClicked;
    };

    class SConstructor : public SCompoundWidget
    {
    public:
        FString ReadStatus() const { return Status; }
        void RunBattleTest() { Test(); }
        SLATE_BEGIN_ARGS(SConstructor) {} SLATE_ARGUMENT(UTGBattleScenario*, Scenario) SLATE_END_ARGS()
        void Construct(const FArguments& Args)
        {
            Scenario.Reset(Args._Scenario);
            for (const TCHAR* Name : {TEXT("Automatic"), TEXT("Manual"), TEXT("Mixed")}) Modes.Add(MakeShared<FString>(Name));
            PaintModes = {MakeShared<FString>(TEXT("Assign selected squad")), MakeShared<FString>(TEXT("Paint allied zone")), MakeShared<FString>(TEXT("Paint enemy zone"))};
            AssetPath = Scenario.IsValid() ? Scenario->GetPathName() : TEXT("/Game/BattleConstructor/Scenarios/DA_CustomBattle");
            ChildSlot
            [SNew(SBorder).Padding(12).BorderBackgroundColor(FLinearColor(.025f,.035f,.055f))
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(STextBlock).Text(Txt(TEXT("BATTLE CONSTRUCTOR"))).Font(FAppStyle::GetFontStyle("HeadingExtraSmall"))]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1)[SNew(SEditableTextBox).Text_Lambda([this]{return Txt(AssetPath);}).OnTextChanged_Lambda([this](const FText& T){AssetPath=T.ToString();})]
                        + SHorizontalBox::Slot().AutoWidth().Padding(6,0)[Button(TEXT("Load"), [this]{Load();})]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)[Button(TEXT("New / Copy"), [this]{Create();})]
                        + SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Save preset"), [this]{Save();})]]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(Txt(TEXT("Placement: ")))]
                        + SHorizontalBox::Slot().AutoWidth()[SNew(SComboBox<TSharedPtr<FString>>).OptionsSource(&Modes)
                            .OnGenerateWidget_Lambda([](auto V){return SNew(STextBlock).Text(Txt(*V));})
                            .OnSelectionChanged_Lambda([this](auto V,ESelectInfo::Type){if (Scenario.IsValid() && V){Change();Scenario->Battle.Placement=ETGBattlePlacement(Modes.IndexOfByKey(V));Refresh();}})
                            [SNew(STextBlock).Text_Lambda([this]{return Txt(Scenario.IsValid() ? *Modes[int32(Scenario->Battle.Placement)] : TEXT("No preset"));})]]
                        + SHorizontalBox::Slot().AutoWidth().Padding(18,0,6,0).VAlign(VAlign_Center)[SNew(STextBlock).Text(Txt(TEXT("Board click: ")))]
                        + SHorizontalBox::Slot().AutoWidth()[SNew(SComboBox<TSharedPtr<FString>>).OptionsSource(&PaintModes)
                            .OnGenerateWidget_Lambda([](auto V){return SNew(STextBlock).Text(Txt(*V));})
                            .OnSelectionChanged_Lambda([this](auto V,ESelectInfo::Type){PaintMode=PaintModes.IndexOfByKey(V);})
                            [SNew(STextBlock).Text_Lambda([this]{return Txt(*PaintModes[PaintMode]);})]]
                        + SHorizontalBox::Slot().AutoWidth().Padding(12,0)[Button(TEXT("Default zones"),[this]{if(Scenario.IsValid()){Change();Scenario->Battle.Layout.AllyStartHexes.Reset();Scenario->Battle.Layout.EnemyStartHexes.Reset();Refresh();}})]
                        + SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Refresh terrain"),[this]{if(auto* Grid=FindGrid())Grid->GenerateGrid();Refresh();})]
                        + SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right)[Button(TEXT("Test battle"),[this]{Test();})]]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                    [SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(Txt(TEXT("Arena: ")))]
                        + SHorizontalBox::Slot().FillWidth(1)[SNew(SEditableTextBox).Text_Lambda([this]{return Txt(Scenario.IsValid()?Scenario->Battle.ArenaMap.ToSoftObjectPath().GetLongPackageName():TEXT(""));})
                            .OnTextCommitted_Lambda([this](const FText& T,ETextCommit::Type){if(Scenario.IsValid()){FString Path=T.ToString();if(!FPackageName::DoesPackageExist(Path)){Status=TEXT("Arena package does not exist.");bValid=false;return;}Change();Scenario->Battle.ArenaMap=TSoftObjectPtr<UWorld>(FSoftObjectPath(Path+TEXT(".")+FPackageName::GetShortName(Path)));Refresh();}})]
                        + SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[Button(TEXT("Open arena"),[this]{OpenArena();})]]
                    + SVerticalBox::Slot().FillHeight(1)
                    [SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().MaxWidth(290).FillWidth(.28f).Padding(0,0,10,0)
                        [SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1)[SNew(STextBlock).Text_Lambda([this]{return Txt(FString::Printf(TEXT("ALLIES (%d squads)"),Scenario.IsValid()?Scenario->Battle.Allies.Num():0));}).ColorAndOpacity(AllyColor)]
                                + SHorizontalBox::Slot().AutoWidth()[Button(TEXT("+ Add"),[this]{Add(0);})]]
                            + SVerticalBox::Slot().FillHeight(1).Padding(0,6,0,14)[SAssignNew(AllyList,SScrollBox)]
                            + SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1)[SNew(STextBlock).Text_Lambda([this]{return Txt(FString::Printf(TEXT("ENEMIES (%d squads)"),Scenario.IsValid()?Scenario->Battle.Enemies.Num():0));}).ColorAndOpacity(EnemyColor)]
                                + SHorizontalBox::Slot().AutoWidth()[Button(TEXT("+ Add"),[this]{Add(1);})]]
                            + SVerticalBox::Slot().FillHeight(1).Padding(0,6,0,0)[SAssignNew(EnemyList,SScrollBox)]]
                        + SHorizontalBox::Slot().FillWidth(1)
                        [SNew(SBorder).Padding(8).BorderBackgroundColor(FLinearColor(.035f,.05f,.075f))
                            [SNew(SHexBoard).GetScenario([this]{return Scenario.Get();}).GetPlan([this]() -> const TArray<FTGBattlePlacementEntry>& {return Plan;})
                                .GetSelected([this]{auto* S=Selected();return S?S->SquadId:NAME_None;}).OnHexClicked([this](auto H){Click(H);})]]
                        + SHorizontalBox::Slot().MaxWidth(275).FillWidth(.27f).Padding(12,0,0,0)
                        [SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Details,SVerticalBox)]]]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)
                    [SNew(STextBlock).Text(Txt(TEXT("Select a squad, then click a hex to pin it. Manual pins are reserved before automatic placement. Zone paint order is deployment priority."))).AutoWrapText(true)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)
                    [SNew(SBox).MaxDesiredHeight(110)[SNew(SScrollBox)+SScrollBox::Slot()[SNew(STextBlock).Text_Lambda([this]{return Txt(Status);}).AutoWrapText(true)
                        .ColorAndOpacity_Lambda([this]{return FSlateColor(bValid?FLinearColor(.35f,1.f,.5f):FLinearColor(1.f,.48f,.3f));})]]]
                ]
            ];
            RefreshUnits();Refresh();
        }

    private:
        TStrongObjectPtr<UTGBattleScenario> Scenario;
        FString AssetPath, Status;
        bool bValid=false;
        int32 Team=0, SelectedIndex=INDEX_NONE, PaintMode=0;
        TArray<TSharedPtr<FString>> Modes,PaintModes,UnitOptions;
        TArray<FTGBattlePlacementEntry> Plan;
        TSharedPtr<SScrollBox> AllyList,EnemyList;
        TSharedPtr<SVerticalBox> Details;

        TSharedRef<SWidget> Button(const FString& Label,TFunction<void()> Fn)
        {return SNew(SButton).Text(Txt(Label)).OnClicked_Lambda([Fn]{Fn();return FReply::Handled();});}
        TArray<FTGBattleSquad>& Army(int32 Side) {return Side==0?Scenario->Battle.Allies:Scenario->Battle.Enemies;}
        FTGBattleSquad* Selected(){return Scenario.IsValid()&&Army(Team).IsValidIndex(SelectedIndex)?&Army(Team)[SelectedIndex]:nullptr;}
        void Change(){if(Scenario.IsValid()){Scenario->Modify();Scenario->MarkPackageDirty();}}
        void RefreshUnits()
        {
            UnitOptions.Reset();
            if(Scenario.IsValid())if(auto* Table=UTGBattlePlanningLibrary::GetUnitTable(Scenario->Battle))
            {auto Names=Table->GetRowNames();Names.Sort(FNameLexicalLess());for(auto Name:Names)UnitOptions.Add(MakeShared<FString>(Name.ToString()));}
        }
        void Add(int32 Side)
        {
            if(!Scenario.IsValid())return;
            Change();FTGBattleSquad S;S.SquadId=FName(*FString::Printf(TEXT("%s_%s"),Side==0?TEXT("Ally"):TEXT("Enemy"),*FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8)));
            if(UnitOptions.Num())S.UnitId=FName(**UnitOptions[0]);S.Count=10;
            Army(Side).Add(S);Team=Side;SelectedIndex=Army(Side).Num()-1;Refresh();
        }
        void Refresh()
        {
            Plan.Reset();TArray<FString> Errors;
            bValid=Scenario.IsValid()&&UTGBattlePlanningLibrary::ResolveDeployment(FindGrid(),Scenario->Battle,Plan,Errors,true);
            Status=bValid?FString::Printf(TEXT("Ready: %d squads placed. No conflicting or blocked start hexes."),Plan.Num()):FString::Join(Errors,TEXT("\n"));
            if(!Scenario.IsValid())Status=TEXT("No scenario loaded.");
            if(!bValid&&Scenario.IsValid()&&FindGrid())
                for(int32 Side=0;Side<2;++Side)for(const auto& S:Army(Side))if(S.bManualHex)
                {FTGBattlePlacementEntry E;E.Squad=S;E.TeamId=Side;E.Hex=S.StartHex;Plan.Add(E);}
            RebuildList(0,AllyList);RebuildList(1,EnemyList);RebuildDetails();
        }
        void RebuildList(int32 Side,TSharedPtr<SScrollBox> List)
        {
            if(!List)return;List->ClearChildren();if(!Scenario.IsValid())return;
            for(int32 I=0;I<Army(Side).Num();++I)
            {
                const auto& S=Army(Side)[I];
                const FString Position=!S.StartSlot.IsNone()?S.StartSlot.ToString():S.bManualHex?FString::Printf(TEXT("Hex %d,%d"),S.StartHex.Q,S.StartHex.R):TEXT("Auto");
                List->AddSlot().Padding(0,0,0,6)
                [SNew(SButton).ButtonColorAndOpacity(Team==Side&&SelectedIndex==I?Gold:FLinearColor(.12f,.15f,.2f))
                    .OnClicked_Lambda([this,Side,I]{Team=Side;SelectedIndex=I;Refresh();return FReply::Handled();})
                    [SNew(STextBlock).Text(Txt(FString::Printf(TEXT("%s  x%d\n%s | %s"),*S.UnitId.ToString(),S.Count,*S.SquadId.ToString(),*Position))).AutoWrapText(true)]];
            }
        }
        void Label(const FString& Text)
        {Details->AddSlot().AutoHeight().Padding(0,10,0,4)[SNew(STextBlock).Text(Txt(Text)).ColorAndOpacity(Gold)];}
        void RebuildDetails()
        {
            if(!Details)return;Details->ClearChildren();auto* S=Selected();if(!S){Label(TEXT("Select a squad to edit"));return;}
            Label(TEXT("SQUAD SETTINGS"));
            Label(TEXT("Squad ID"));
            Details->AddSlot().AutoHeight()[SNew(SEditableTextBox).Text(Txt(S->SquadId.ToString())).OnTextCommitted_Lambda([this](const FText& T,ETextCommit::Type){if(auto* V=Selected()){Change();V->SquadId=FName(*T.ToString());Refresh();}})];
            Label(TEXT("Unit type (data table)"));
            Details->AddSlot().AutoHeight()[SNew(SComboBox<TSharedPtr<FString>>).OptionsSource(&UnitOptions)
                .OnGenerateWidget_Lambda([](auto V){return SNew(STextBlock).Text(Txt(*V));})
                .OnSelectionChanged_Lambda([this](auto V,ESelectInfo::Type){if(auto* S=Selected();S&&V){Change();S->UnitId=FName(**V);Refresh();}})
                [SNew(STextBlock).Text_Lambda([this]{auto* V=Selected();return Txt(V?V->UnitId.ToString():TEXT(""));})]];
            Label(TEXT("Soldiers in squad"));
            Details->AddSlot().AutoHeight()[SNew(SSpinBox<int32>).MinValue(1).MaxValue(TOptional<int32>()).MinSliderValue(1).MaxSliderValue(1000).Value(S->Count)
                .OnValueCommitted_Lambda([this](int32 N,ETextCommit::Type){if(auto* V=Selected()){Change();V->Count=N;Refresh();}})];
            Label(TEXT("Wounded soldier HP (0 = full)"));
            Details->AddSlot().AutoHeight()[SNew(SSpinBox<int32>).MinValue(0).MaxValue(TOptional<int32>()).MinSliderValue(0).MaxSliderValue(100).Value(S->WoundedUnitHealth)
                .OnValueCommitted_Lambda([this](int32 N,ETextCommit::Type){if(auto* V=Selected()){Change();V->WoundedUnitHealth=N;Refresh();}})];
            Details->AddSlot().AutoHeight().Padding(0,12,0,6)[SNew(SCheckBox).IsChecked(S->bManualHex?ECheckBoxState::Checked:ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([this](auto State){if(auto* V=Selected()){Change();V->bManualHex=State==ECheckBoxState::Checked;if(V->bManualHex&&Scenario->Battle.Placement==ETGBattlePlacement::Automatic)Scenario->Battle.Placement=ETGBattlePlacement::Mixed;Refresh();}})
                [SNew(STextBlock).Text(Txt(TEXT("Pin to a specific hex")))]];
            Label(TEXT("Start hex Q / R"));
            Details->AddSlot().AutoHeight()[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[SNew(SSpinBox<int32>).Value(S->StartHex.Q).OnValueCommitted_Lambda([this](int32 N,ETextCommit::Type){if(auto* V=Selected())AssignHex(FTGBattleHex(N,V->StartHex.R));})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[SNew(SSpinBox<int32>).Value(S->StartHex.R).OnValueCommitted_Lambda([this](int32 N,ETextCommit::Type){if(auto* V=Selected())AssignHex(FTGBattleHex(V->StartHex.Q,N));})]];
            Label(TEXT("Named start slot (optional)"));
            Details->AddSlot().AutoHeight()[SNew(SEditableTextBox).Text(Txt(S->StartSlot.IsNone()?TEXT(""):S->StartSlot.ToString()))
                .OnTextCommitted_Lambda([this](const FText& T,ETextCommit::Type){if(auto* V=Selected()){Change();V->StartSlot=FName(*T.ToString());if(!V->StartSlot.IsNone()&&Scenario->Battle.Placement==ETGBattlePlacement::Automatic)Scenario->Battle.Placement=ETGBattlePlacement::Mixed;Refresh();}})];
            Details->AddSlot().AutoHeight().Padding(0,12,0,6)[SNew(SCheckBox).IsChecked(S->bOverrideFacing?ECheckBoxState::Checked:ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([this](auto State){if(auto* V=Selected()){Change();V->bOverrideFacing=State==ECheckBoxState::Checked;Refresh();}})
                [SNew(STextBlock).Text(Txt(TEXT("Override facing direction")))]];
            Details->AddSlot().AutoHeight()[SNew(SSpinBox<float>).Value(S->FacingYaw).MinSliderValue(-180.f).MaxSliderValue(180.f)
                .OnValueCommitted_Lambda([this](float N,ETextCommit::Type){if(auto* V=Selected()){Change();V->FacingYaw=N;V->bOverrideFacing=true;Refresh();}})];
            Details->AddSlot().AutoHeight().Padding(0,14,0,0)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Button(TEXT("Duplicate"),[this]{if(auto* V=Selected()){const auto Copy=*V;Add(Team);auto Id=Selected()->SquadId;*Selected()=Copy;Selected()->SquadId=Id;Selected()->bManualHex=false;Selected()->StartSlot=NAME_None;Refresh();}})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[Button(TEXT("Remove"),[this]{if(Selected()){Change();Army(Team).RemoveAt(SelectedIndex);SelectedIndex=INDEX_NONE;Refresh();}})]];
            if(auto* Table=UTGBattlePlanningLibrary::GetUnitTable(Scenario->Battle))if(const auto* Row=Table->FindRow<FUnitDataRow>(S->UnitId,TEXT("Constructor details"),false))
            {
                Label(TEXT("BASE UNIT STATS"));
                Details->AddSlot().AutoHeight()[SNew(STextBlock).Text(Txt(FString::Printf(TEXT("Health: %d\nAttack: %d   Defence: %d\nInitiative: %d   Speed: %d\nDamage: %d - %d\nRange: %d   Penetration: %d\nLeadership: %d\n\nRead from the unit table."),
                    Row->MaxHealth,Row->AttackRating,Row->DefenseRating,Row->Initiative,Row->Speed,Row->MinDamage,Row->MaxDamage,Row->AttackRange,Row->ArmorPenetration,Row->Leadership))).AutoWrapText(true)];
            }
        }
        void Click(FTGBattleHex Hex)
        {
            if(!Scenario.IsValid())return;
            if(PaintMode)
            {
                Change();auto& Zone=PaintMode==1?Scenario->Battle.Layout.AllyStartHexes:Scenario->Battle.Layout.EnemyStartHexes;
                auto& Other=PaintMode==1?Scenario->Battle.Layout.EnemyStartHexes:Scenario->Battle.Layout.AllyStartHexes;
                if(Zone.Contains(Hex))Zone.Remove(Hex);else{Zone.Add(Hex);Other.Remove(Hex);}Refresh();return;
            }
            AssignHex(Hex);
        }
        void AssignHex(FTGBattleHex Hex)
        {
            if(auto* S=Selected())
            {
                Change();S->bManualHex=true;S->StartHex=Hex;S->StartSlot=NAME_None;
                if(Scenario->Battle.Placement==ETGBattlePlacement::Automatic)Scenario->Battle.Placement=ETGBattlePlacement::Mixed;
                Refresh();
            }
        }
        void OpenArena()
        {
            if(!Scenario.IsValid()||!GEditor)return;
            UWorld* Current=GEditor->GetEditorWorldContext().World();
            if(Current&&Current->GetOutermost()->IsDirty())
            {Status=TEXT("Save or discard changes to the current level before opening another arena.");bValid=false;return;}
            FEditorFileUtils::LoadMap(Scenario->Battle.ArenaMap.ToSoftObjectPath().GetLongPackageName(),false,true);
            Refresh();
        }
        void Load()
        {
            auto* Value=LoadObject<UTGBattleScenario>(nullptr,*AssetPath);
            if(!Value){Status=TEXT("Scenario not found. Enter its full /Game/... asset path.");bValid=false;return;}
            Scenario.Reset(Value);SelectedIndex=INDEX_NONE;RefreshUnits();Refresh();
        }
        void Create()
        {
            FString PackageName=AssetPath;int32 Dot;if(PackageName.FindChar('.',Dot))PackageName.LeftInline(Dot);
            if(!PackageName.StartsWith(TEXT("/Game/BattleConstructor/"))||!FPackageName::IsValidLongPackageName(PackageName))
            {Status=TEXT("New presets must have a valid path inside /Game/BattleConstructor/.");bValid=false;return;}
            if(FPackageName::DoesPackageExist(PackageName)||FindPackage(nullptr,*PackageName))
            {Status=TEXT("That asset already exists. Use Load or enter a different path.");bValid=false;return;}
            const FTGBattleRequest Copy=Scenario.IsValid()?Scenario->Battle:FTGBattleRequest();
            auto* Package=CreatePackage(*PackageName);
            auto* Value=NewObject<UTGBattleScenario>(Package,FName(*FPackageName::GetShortName(PackageName)),RF_Public|RF_Standalone|RF_Transactional);
            Value->Battle=Copy;FAssetRegistryModule::AssetCreated(Value);Value->MarkPackageDirty();
            Scenario.Reset(Value);AssetPath=Value->GetPathName();SelectedIndex=INDEX_NONE;RefreshUnits();Refresh();
        }
        bool Save()
        {
            if(!Scenario.IsValid())return false;
            auto* Package=Scenario->GetOutermost();
            if(!Package->GetName().StartsWith(TEXT("/Game/BattleConstructor/")))
            {Status=TEXT("Save is limited to /Game/BattleConstructor/. Copy this preset to that folder first.");bValid=false;return false;}
            const FString Filename=FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true);
            FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;
            const bool Saved=UPackage::SavePackage(Package,Scenario.Get(),*Filename,Args);
            Status=Saved?TEXT("Preset saved: ")+Filename:TEXT("Preset could not be saved.");bValid=Saved;return Saved;
        }
        void Test()
        {
            Refresh();if(!bValid||!Save())return;
            const FString Map=Scenario->Battle.ArenaMap.ToSoftObjectPath().GetLongPackageName();
            const FString Args=FString::Printf(TEXT("\"%s\" %s?game=/Script/TheGame.TGBattleGameMode -game -windowed -ResX=1600 -ResY=900 -NoLiveCoding -TGBattleScenario=\"%s\""),
                *FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()),*Map,*Scenario->GetPathName());
            FProcHandle Process=FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(),*Args,true,false,false,nullptr,0,nullptr,nullptr);
            if(Process.IsValid()){FPlatformProcess::CloseProc(Process);Status=TEXT("Test battle launched in a separate window. Close that window to finish the test.");}
            else{Status=TEXT("Could not launch the test battle.");bValid=false;}
        }
    };
}

void OpenTGBattleConstructor(UTGBattleScenario* Scenario)
{
    if(IsRunningCommandlet()||!FSlateApplication::IsInitialized())return;
    if(auto Previous=TGBattleEditor::OpenWindow.Pin())Previous->RequestDestroyWindow();
    if(!Scenario)Scenario=LoadObject<UTGBattleScenario>(nullptr,TEXT("/Game/BattleConstructor/Scenarios/DA_BattleDemo_Mixed"));
    // Level actors can run construction before the floor's collision is registered.
    // Refresh derived grid data only; no level is saved by this editor operation.
    if(auto* Grid=TGBattleEditor::FindGrid())Grid->GenerateGrid();
    auto Panel=SNew(TGBattleEditor::SConstructor).Scenario(Scenario);
    TGBattleEditor::OpenPanel=Panel;
    auto Window=SNew(SWindow).Title(TGBattleEditor::Txt(TEXT("TheGame - Battle Constructor"))).ClientSize(FVector2D(1380,860)).SupportsMaximize(true)[Panel];
    TGBattleEditor::OpenWindow=Window;
    FSlateApplication::Get().AddWindow(Window);
}

static FAutoConsoleCommand TGBattleBuilderCommand(TEXT("TGBattle.Builder"),TEXT("Open the battle constructor. Optional argument: scenario asset path."),
    FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
    {OpenTGBattleConstructor(Args.Num()?LoadObject<UTGBattleScenario>(nullptr,*Args[0]):nullptr);}));
#endif

void UTGBattleEditorLibrary::OpenBattleConstructor(UTGBattleScenario* Scenario)
{
#if WITH_EDITOR
    OpenTGBattleConstructor(Scenario);
#endif
}

bool UTGBattleEditorLibrary::TestConstructorClick(float WindowX, float WindowY)
{
#if WITH_EDITOR
    auto Window=TGBattleEditor::OpenWindow.Pin();
    if(!Window)return false;
    auto& App=FSlateApplication::Get();
    const FVector2D Pos=Window->GetPositionInScreen()+FVector2D(WindowX,WindowY);
    const FWidgetPath Path=App.LocateWindowUnderMouse(Pos,{Window.ToSharedRef()},true);
    if(!Path.IsValid())return false;
    const FPointerEvent Down(0,Pos,Pos,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0.f,FModifierKeysState());
    const FPointerEvent Up(0,Pos,Pos,TSet<FKey>{},EKeys::LeftMouseButton,0.f,FModifierKeysState());
    App.RoutePointerMoveEvent(Path,Up,true);
    App.RoutePointerDownEvent(Path,Down);
    App.RoutePointerUpEvent(Path,Up);
    return true;
#else
    return false;
#endif
}

bool UTGBattleEditorLibrary::TestConstructorText(const FString& Text,bool bCommit)
{
#if WITH_EDITOR
    if(!TGBattleEditor::OpenWindow.IsValid())return false;
    auto& App=FSlateApplication::Get();
    const FModifierKeysState Control(false,false,true,false,false,false,false,false,false);
    App.ProcessKeyDownEvent(FKeyEvent(EKeys::A,Control,0,false,0,0));
    for(TCHAR Character:Text)App.ProcessKeyCharEvent(FCharacterEvent(Character,FModifierKeysState(),0,false));
    if(bCommit)
    {
        App.ProcessKeyDownEvent(FKeyEvent(EKeys::Enter,FModifierKeysState(),0,false,0,0));
        App.ProcessKeyUpEvent(FKeyEvent(EKeys::Enter,FModifierKeysState(),0,false,0,0));
    }
    return true;
#else
    return false;
#endif
}

bool UTGBattleEditorLibrary::SaveConstructorScreenshot(const FString& Filename)
{
#if WITH_EDITOR
    auto Window=TGBattleEditor::OpenWindow.Pin();
    if(!Window)return false;
    const FString Full=FPaths::ConvertRelativePathToFull(Filename);
    if(!FPaths::IsUnderDirectory(Full,FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir())))return false;
    TArray<FColor> Pixels;FIntVector Size;
    if(!FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(),Pixels,Size))return false;
    TArray64<uint8> Compressed;
    FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Compressed);
    return FFileHelper::SaveArrayToFile(Compressed,*Full);
#else
    return false;
#endif
}

FString UTGBattleEditorLibrary::GetConstructorStatus()
{
#if WITH_EDITOR
    if(auto Panel=TGBattleEditor::OpenPanel.Pin())return Panel->ReadStatus();
#endif
    return TEXT("Constructor window is not open.");
}

bool UTGBattleEditorLibrary::TestConstructorLaunch()
{
#if WITH_EDITOR
    if(auto Panel=TGBattleEditor::OpenPanel.Pin())
    {
        Panel->RunBattleTest();
        return Panel->ReadStatus().StartsWith(TEXT("Test battle launched"));
    }
#endif
    return false;
}
