#include "QuestJournal/TGQuestJournalScroll.h"

#include "Components/ScrollBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElementTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/Layout/SScrollBarTrack.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace
{
    FSlateBrush TextureBrush(UTexture2D* Texture,FVector2D Size,FMargin Margin=FMargin())
    {
        FSlateBrush B;B.SetResourceObject(Texture);B.ImageSize=Size;B.Margin=Margin;
        B.DrawAs=Margin==FMargin()?ESlateBrushDrawType::Image:ESlateBrushDrawType::Box;
        return B;
    }

    class SJournalTrack : public SScrollBarTrack
    {
    public:
        void SetArtMinimum(float Height){MinThumbSize=Height;Invalidate(EInvalidateWidgetReason::Layout);}
    };

    class SJournalBar : public SScrollBar
    {
    public:
        FSlateBrush ThumbParts[5];
        void SetArt(UTexture2D* Texture,float Width)
        {
            // Slate's default 35-unit minimum compresses this tall source artwork.
            // Keep the native track algorithm, but give it the actual art's minimum.
            auto PreviousTrack=Track;
            auto ArtTrack=SNew(SJournalTrack).Orientation(Orient_Vertical)
                .TopSlot()[PreviousTrack->GetChildren()->GetChildAt(0)]
                .ThumbSlot()[DragThumb.ToSharedRef()]
                .BottomSlot()[PreviousTrack->GetChildren()->GetChildAt(1)];
            ArtTrack->SetArtMinimum(Width*1099.f/592.f);
            Track=ArtTrack;
            BackgroundBorder->SetContent(ArtTrack);
            SetEnabled(TAttribute<bool>(Track.ToSharedRef(),&SScrollBarTrack::IsNeeded));
            // Preserve the caps and the complete three-stripe grip at the source aspect.
            // Only the two plain bronze bands stretch with the real thumb geometry.
            const float Starts[]={0.f,.24f,.25f,.75f,.75f};
            const float Ends[]={.25f,.25f,.75f,.76f,1.f};
            for(int32 I=0;I<5;++I)
            {
                ThumbParts[I]=TextureBrush(Texture,FVector2D(44,82));
                ThumbParts[I].SetUVRegion(FBox2f(FVector2f(0,Starts[I]),FVector2f(1,Ends[I])));
            }
        }
        virtual void SetState(float Offset,float Fraction,bool bNotify=false) override
        {
            SScrollBar::SetState(Offset,Fraction,bNotify);
            if(DragThumb)DragThumb->SetVisibility(IsNeeded()?EVisibility::Visible:EVisibility::Hidden);
        }
        virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Cull,FSlateWindowElementList& Out,
            int32 Layer,const FWidgetStyle& StyleIn,bool bParentEnabled) const override
        {
            const int32 Last=SScrollBar::OnPaint(Args,G,Cull,Out,Layer,StyleIn,bParentEnabled);
            if(!IsNeeded()||!DragThumb)return Last;
            const FGeometry Thumb=FindChildGeometry(G,DragThumb.ToSharedRef());
            const FVector2D Size=Thumb.GetLocalSize();
            if(Size.X<=0||Size.Y<=0)return Last;
            // The stock track still owns positioning, proportional size and mouse capture.
            const float ArtHeight=FMath::Min(Size.Y,Size.X*1099.f/592.f);
            const float Extra=FMath::Max(0.f,float(Size.Y)-ArtHeight)*.5f;
            const float Heights[]={ArtHeight*.25f,Extra,ArtHeight*.5f,Extra,ArtHeight*.25f};
            const float Brightness=IsScrolling()?.78f:IsHovered()?1.10f:1.f;
            const FLinearColor Tint=StyleIn.GetColorAndOpacityTint()*FLinearColor(Brightness,Brightness,Brightness,1);
            float Y=0;
            for(int32 I=0;I<5;++I)
            {
                if(Heights[I]>0)
                    FSlateDrawElement::MakeBox(Out,Last+1,Thumb.ToPaintGeometry(FVector2D(Size.X,Heights[I]),FSlateLayoutTransform(FVector2D(0,Y))),&ThumbParts[I],ESlateDrawEffect::None,Tint);
                Y+=Heights[I];
            }
            return Last+1;
        }
    };

    // Disabled arrows keep their bronze art; the explicit tint supplies the disabled
    // appearance without Slate's additional grey filter. The parent button stays disabled.
    class SJournalArrowImage : public SImage
    {
    public:
        virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Cull,FSlateWindowElementList& Out,
            int32 Layer,const FWidgetStyle& StyleIn,bool bParentEnabled) const override
        {
            return SImage::OnPaint(Args,G,Cull,Out,Layer,StyleIn,true);
        }
    };
}

void UTGQuestScrollBar::SetTarget(UScrollBox* Target){TargetBox=Target;}
TSharedPtr<SScrollBar> UTGQuestScrollBar::GetSlateBar(){if(!Bar)BarRoot=TakeWidget();return Bar;}

TSharedRef<SWidget> UTGQuestScrollBar::RebuildWidget()
{
    const FSlateNoResource None;
    BarStyle=FScrollBarStyle();
    TrackBrush=TextureBrush(TrackTexture,FVector2D(BarWidth,300));
    BarStyle.VerticalBackgroundImage=None;
    BarStyle.VerticalTopSlotImage=None;BarStyle.VerticalBottomSlotImage=None;
    BarStyle.NormalThumbImage=None;
    BarStyle.HoveredThumbImage=BarStyle.NormalThumbImage;
    BarStyle.DraggedThumbImage=BarStyle.NormalThumbImage;
    BarStyle.Thickness=BarWidth;
    auto Styled=SNew(SJournalBar).Style(&BarStyle).Thickness(FVector2D(BarWidth,BarWidth*1099.f/592.f))
        .Padding(0).AlwaysShowScrollbar(false).AlwaysShowScrollbarTrack(true).HideWhenNotInUse(false).ScrollbarDisabledVisibility(EVisibility::Visible);
    Styled->SetArt(ThumbTexture,BarWidth);Bar=Styled;
    ArrowBrush=TextureBrush(ArrowTexture,FVector2D(BarWidth,BarWidth*815.f/835.f));
    ArrowStyle=FButtonStyle().SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    auto Arrow=[this](float Direction)
    {
        auto Art=SNew(SJournalArrowImage).Image(&ArrowBrush);
        if(Direction>0){Art->SetRenderTransform(FSlateRenderTransform(FQuat2D(PI)));Art->SetRenderTransformPivot(FVector2D(.5f,.5f));}
        auto ArrowButton=SNew(SButton).ButtonStyle(&ArrowStyle).ForegroundColor(FLinearColor::White).IsFocusable(true)
                .IsEnabled_Lambda([this,Direction]{return Bar&&Bar->IsNeeded()&&(Direction<0?Bar->DistanceFromTop()>.0001f:Bar->DistanceFromBottom()>.0001f);})
                .OnClicked_Lambda([this,Direction]{return Step(Direction);})[Art];
        TWeakPtr<SButton> WeakButton=ArrowButton;
        Art->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([WeakButton]
        {
            auto Button=WeakButton.Pin();
            const float Tint=!Button||!Button->IsEnabled()?.82f:Button->IsPressed()?.72f:(Button->IsHovered()||Button->HasKeyboardFocus())?1.15f:1.f;
            return FSlateColor(FLinearColor(Tint,Tint,Tint,1));
        }));
        return SNew(SBox).HeightOverride(BarWidth).WidthOverride(BarWidth)[ArrowButton];
    };
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SImage).Image(&TrackBrush).Visibility(EVisibility::HitTestInvisible)]
        +SOverlay::Slot()[SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Arrow(-1)]
        +SVerticalBox::Slot().FillHeight(1)[Styled]
        +SVerticalBox::Slot().AutoHeight()[Arrow(1)]];
}

FReply UTGQuestScrollBar::Step(float Direction)
{
    if(auto* Target=TargetBox.Get())Target->SetScrollOffset(FMath::Clamp(Target->GetScrollOffset()+Direction*ArrowStep,0.f,Target->GetScrollOffsetOfEnd()));
    return FReply::Handled();
}

void UTGQuestScrollBar::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);Bar.Reset();BarRoot.Reset();
}

TSharedRef<SWidget> UTGQuestScrollBox::RebuildWidget()
{
    if(!ExternalBar)return Super::RebuildWidget();
    ExternalBar->SetTarget(this);
    JournalScrollStyle=FScrollBoxStyle();
    const FSlateNoResource None;
    JournalScrollStyle.TopShadowBrush=None;JournalScrollStyle.BottomShadowBrush=None;
    JournalScrollStyle.LeftShadowBrush=None;JournalScrollStyle.RightShadowBrush=None;
    MyScrollBox=SNew(SScrollBox).Style(&JournalScrollStyle).ExternalScrollbar(ExternalBar->GetSlateBar())
        .Orientation(Orient_Vertical).ConsumeMouseWheel(EConsumeMouseWheel::Always).AllowOverscroll(EAllowOverscroll::No)
        .AnimateWheelScrolling(false).ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)
        .OnUserScrolled(BIND_UOBJECT_DELEGATE(FOnUserScrolled,SlateHandleUserScrolled));
    for(auto& ChildSlot:Slots)if(auto* Typed=Cast<UScrollBoxSlot>(ChildSlot.Get())){Typed->Parent=this;Typed->BuildSlot(MyScrollBox.ToSharedRef());}
    return MyScrollBox.ToSharedRef();
}

void UTGQuestScrollBox::SynchronizeProperties()
{
    if(!ExternalBar){Super::SynchronizeProperties();return;}
    UPanelWidget::SynchronizeProperties();
    if(MyScrollBox){MyScrollBox->SetScrollOffset(DesiredScrollOffset);MyScrollBox->SetAllowOverscroll(EAllowOverscroll::No);}
}
