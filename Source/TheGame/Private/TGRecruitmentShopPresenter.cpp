#include "TGRecruitmentShopPresenter.h"

#include "TGRecruiter.h"
#include "TGQuest.h"
#include "TGUnit.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"

namespace
{
    const TCHAR* RowSuffixes[]={TEXT("Archer"),TEXT("CityGuard"),TEXT("Militia")};
    template<class T>T* Find(UUserWidget* Widget,FName Name)
    {return Widget&&Widget->WidgetTree?Cast<T>(Widget->WidgetTree->FindWidget(Name)):nullptr;}
    FText Number(int64 Value)
    {FNumberFormattingOptions Format;Format.SetUseGrouping(false);return FText::AsNumber(Value,&Format);}
    void Text(UUserWidget* Widget,FName Name,const FText& Value)
    {if(auto* Field=Find<UTextBlock>(Widget,Name))Field->SetText(Value);}
    FText Reason(ETGHeroStateResult Result)
    {
        switch(Result)
        {
        case ETGHeroStateResult::InsufficientGold:return NSLOCTEXT("Recruitment","NoGold","Недостатньо золота");
        case ETGHeroStateResult::NotEnoughLeadership:return NSLOCTEXT("Recruitment","NoLeadership","Досягнуто межі загону за лідерством");
        case ETGHeroStateResult::ArmyFull:return NSLOCTEXT("Recruitment","ArmyFull","Усі три місця в армії зайняті");
        case ETGHeroStateResult::InvalidRecruiter:return NSLOCTEXT("Recruitment","SellerUnavailable","Вербувальник недоступний або надто далеко");
        default:return NSLOCTEXT("Recruitment","Unavailable","Цей боєць недоступний");
        }
    }
}

bool UTGRecruitmentShopPresenter::Initialize(UUserWidget* Shop,APlayerController* Buyer,ATGRecruiter* Recruiter)
{
    Shutdown();
    if(!Shop||!Buyer||!Recruiter)return false;
    View=Shop;Owner=Buyer;Seller=Recruiter;State=UTGHeroStateLibrary::GetHeroState(Buyer);
    if(!State.IsValid())return false;
    // Validate required controls before subscribing or binding anything.
    const FName Controls[]={TEXT("Btn_Increase"),TEXT("Btn_Decrease"),TEXT("Btn_Max"),TEXT("Btn_Recruit")};
    for(const auto Name:Controls)if(!Find<UButton>(Shop,Name))return false;
    for(int32 Index=0;Index<3;++Index)
    {
        auto* Row=Find<UUserWidget>(Shop,FName(*(FString(TEXT("UnitRow_"))+RowSuffixes[Index])));
        if(!Find<UButton>(Row,TEXT("Btn_SelectUnit")))return false;
    }
    FallbackPortrait=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/UI_Images/OpenWorldUI/ArmyUI/WBG_Темно-синя_шкіряна_вставка_з_квітковим_тисненням"));
    MiniPortraits.Add(TEXT("Human_Archer"),LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/RecruitmentShop/Textures/T_Shop_MiniArcher")));
    MiniPortraits.Add(TEXT("Human_Guard"),LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/RecruitmentShop/Textures/T_Shop_MiniCityGuard")));
    MiniPortraits.Add(TEXT("Human_Peasant"),LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/RecruitmentShop/Textures/T_Shop_MiniMilitia")));
    Find<UButton>(Shop,TEXT("Btn_Increase"))->OnClicked.AddUniqueDynamic(this,&ThisClass::IncreaseQuantity);
    Find<UButton>(Shop,TEXT("Btn_Decrease"))->OnClicked.AddUniqueDynamic(this,&ThisClass::DecreaseQuantity);
    Find<UButton>(Shop,TEXT("Btn_Max"))->OnClicked.AddUniqueDynamic(this,&ThisClass::SelectMax);
    Find<UButton>(Shop,TEXT("Btn_Recruit"))->OnClicked.AddUniqueDynamic(this,&ThisClass::Recruit);
    // AddUniqueDynamic needs literal function names; bind the three fixed presentation rows explicitly.
    auto RowButton=[Shop](int32 Index){return Find<UButton>(Find<UUserWidget>(Shop,FName(*(FString(TEXT("UnitRow_"))+RowSuffixes[Index]))),TEXT("Btn_SelectUnit"));};
    RowButton(0)->OnClicked.AddUniqueDynamic(this,&ThisClass::SelectFirst);
    RowButton(1)->OnClicked.AddUniqueDynamic(this,&ThisClass::SelectSecond);
    RowButton(2)->OnClicked.AddUniqueDynamic(this,&ThisClass::SelectThird);
    State->OnHeroStateChanged.AddUniqueDynamic(this,&ThisClass::Refresh);
    if (auto* GI = Buyer->GetGameInstance())
        if (auto* QuestSystem = GI->GetSubsystem<UTGQuestSubsystem>())
        {
            Quests = QuestSystem;
            QuestSystem->OnQuestsChanged.AddUniqueDynamic(this, &ThisClass::Refresh);
        }
    SelectedIndex=Recruiter->Offers.IsEmpty()?INDEX_NONE:0;
    RefreshView(true);return true;
}

void UTGRecruitmentShopPresenter::Shutdown()
{
    if(auto* Campaign=State.Get())Campaign->OnHeroStateChanged.RemoveDynamic(this,&ThisClass::Refresh);
    if (auto* QuestSystem = Quests.Get()) QuestSystem->OnQuestsChanged.RemoveDynamic(this, &ThisClass::Refresh);
    Quests.Reset();
    if(auto* Shop=View.Get())
    {
        if(auto* Button=Find<UButton>(Shop,TEXT("Btn_Increase")))Button->OnClicked.RemoveDynamic(this,&ThisClass::IncreaseQuantity);
        if(auto* Button=Find<UButton>(Shop,TEXT("Btn_Decrease")))Button->OnClicked.RemoveDynamic(this,&ThisClass::DecreaseQuantity);
        if(auto* Button=Find<UButton>(Shop,TEXT("Btn_Max")))Button->OnClicked.RemoveDynamic(this,&ThisClass::SelectMax);
        if(auto* Button=Find<UButton>(Shop,TEXT("Btn_Recruit")))Button->OnClicked.RemoveDynamic(this,&ThisClass::Recruit);
        auto RowButton=[Shop](int32 Index){return Find<UButton>(Find<UUserWidget>(Shop,FName(*(FString(TEXT("UnitRow_"))+RowSuffixes[Index]))),TEXT("Btn_SelectUnit"));};
        if(auto* Button=RowButton(0))Button->OnClicked.RemoveDynamic(this,&ThisClass::SelectFirst);
        if(auto* Button=RowButton(1))Button->OnClicked.RemoveDynamic(this,&ThisClass::SelectSecond);
        if(auto* Button=RowButton(2))Button->OnClicked.RemoveDynamic(this,&ThisClass::SelectThird);
    }
    View.Reset();Owner.Reset();Seller.Reset();State.Reset();FallbackPortrait=nullptr;
    MiniPortraits.Reset();
    Quantity=0;MaxQuantity=0;SelectedIndex=INDEX_NONE;
}

bool UTGRecruitmentShopPresenter::IsForRecruiter(const ATGRecruiter* Recruiter) const
{return Seller.Get()==Recruiter;}

FName UTGRecruitmentShopPresenter::GetSelectedUnitId() const
{
    auto* Recruiter=Seller.Get();
    return Recruiter&&Recruiter->Offers.IsValidIndex(SelectedIndex)?Recruiter->Offers[SelectedIndex].UnitId:NAME_None;
}

void UTGRecruitmentShopPresenter::SelectOffer(int32 Index)
{
    auto* Recruiter=Seller.Get();if(!View.IsValid()||!Recruiter||Index<0||Index>=3||!Recruiter->Offers.IsValidIndex(Index))return;
    SelectedIndex=Index;LastResult=ETGHeroStateResult::Success;RefreshView(true);
}
void UTGRecruitmentShopPresenter::SelectFirst(){SelectOffer(0);}
void UTGRecruitmentShopPresenter::SelectSecond(){SelectOffer(1);}
void UTGRecruitmentShopPresenter::SelectThird(){SelectOffer(2);}
void UTGRecruitmentShopPresenter::IncreaseQuantity()
{Refresh();if(Quantity<MaxQuantity)++Quantity;Refresh();}
void UTGRecruitmentShopPresenter::DecreaseQuantity()
{Refresh();if(Quantity>1)--Quantity;Refresh();}
void UTGRecruitmentShopPresenter::SelectMax(){Refresh();Quantity=MaxQuantity;Refresh();}
void UTGRecruitmentShopPresenter::Recruit()
{
    auto* Campaign=State.Get();if(!View.IsValid()||!Campaign)return;
    // Do not clamp before submitting: a stale request must be rejected, never silently buy another amount.
    LastResult=Campaign->TryRecruit(Owner.Get(),Seller.Get(),GetSelectedUnitId(),Quantity);
    Refresh();
}
void UTGRecruitmentShopPresenter::Refresh(){RefreshView(false);}

void UTGRecruitmentShopPresenter::RefreshView(bool bResetQuantity)
{
    auto* Shop=View.Get();auto* Campaign=State.Get();auto* Recruiter=Seller.Get();
    if(!Shop||!Campaign)return;
    Text(Shop,TEXT("Text_Gold"),FText::Format(NSLOCTEXT("Recruitment","Gold","Золото: {0}"),FText::AsNumber(Campaign->GetGold())));
    Text(Shop,TEXT("Text_HeroLeadership"),FText::Format(NSLOCTEXT("Recruitment","Leadership","Лідерство: {0}"),Number(Campaign->GetLeadership())));
    for(int32 Index=0;Index<3;++Index)
    {
        const FString Suffix=RowSuffixes[Index];
        const auto* Offer=Recruiter&&Recruiter->Offers.IsValidIndex(Index)?&Recruiter->Offers[Index]:nullptr;
        const auto* Row=Offer?Campaign->FindUnitData(Offer->UnitId):nullptr;
        if(auto* Content=Find<UWidget>(Shop,FName(*(TEXT("RowContent_")+Suffix))))Content->SetVisibility(Offer?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
        auto* RowWidget=Find<UUserWidget>(Shop,FName(*(TEXT("UnitRow_")+Suffix)));
        if(RowWidget)RowWidget->SetVisibility(Offer?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
        if(auto* Button=Find<UButton>(RowWidget,TEXT("Btn_SelectUnit")))Button->SetIsEnabled(Row&&Offer->UnitPrice>0);
        Text(Shop,FName(*(TEXT("UnitName_")+Suffix)),Row?Row->UnitName:NSLOCTEXT("Recruitment","Unknown","Немає в наявності"));
        Text(Shop,FName(*(TEXT("UnitPrice_")+Suffix)),Offer?FText::Format(NSLOCTEXT("Recruitment","UnitGold","Золото: {0}"),Number(Offer->UnitPrice)):FText::GetEmpty());
        if(auto* Highlight=Find<UWidget>(Shop,FName(*(TEXT("Selection_")+Suffix))))Highlight->SetVisibility(Offer&&Index==SelectedIndex?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
        if(auto* Image=Find<UImage>(Shop,FName(*(TEXT("MiniPortrait_")+Suffix))))
            if(auto* Material=Image->GetDynamicMaterial())
            {
                const auto* Mini=Offer?MiniPortraits.Find(Offer->UnitId):nullptr;
                UTexture2D* Portrait = Row ? Row->Resolve(Shop->GetWorld()).Portrait : nullptr;
                // The mini material center-crops the source to its frame while preserving its aspect ratio.
                if (Mini && Mini->Get() && (!Row || Portrait == Row->UnitPortrait)) Portrait = Mini->Get();
                if (!Portrait) Portrait = FallbackPortrait.Get();
                Material->SetTextureParameterValue(TEXT("SourceImage"),Portrait);
            }
    }
    const FName UnitId=GetSelectedUnitId();
    const auto Quote=Campaign->GetRecruitmentQuote(Owner.Get(),Recruiter,UnitId);
    MaxQuantity=Quote.MaxRecruitable;
    Quantity=MaxQuantity>0?(bResetQuantity?1:FMath::Clamp(Quantity,1,MaxQuantity)):0;
    Text(Shop,TEXT("Text_Quantity"),Number(Quantity));
    Find<UButton>(Shop,TEXT("Btn_Increase"))->SetIsEnabled(Quantity<MaxQuantity);
    Find<UButton>(Shop,TEXT("Btn_Decrease"))->SetIsEnabled(Quantity>1);
    Find<UButton>(Shop,TEXT("Btn_Max"))->SetIsEnabled(MaxQuantity>0&&Quantity<MaxQuantity);
    auto* Buy=Find<UButton>(Shop,TEXT("Btn_Recruit"));
    Buy->SetIsEnabled(Quote.Result==ETGHeroStateResult::Success&&Quantity>0);
    Buy->SetToolTipText(Quote.Result==ETGHeroStateResult::Success?
        FText::Format(NSLOCTEXT("Recruitment","BuyTooltip","Найняти {0} · золото: {1}"),Number(Quantity),FText::AsNumber(Quote.UnitPrice*Quantity)):Reason(Quote.Result));
    auto* Profile=Find<UUserWidget>(Shop,TEXT("UnitProfile"));
    const auto* Row=Campaign->FindUnitData(UnitId);
    const FEffectiveUnitData EffectiveData = Row ? Row->Resolve(Shop->GetWorld()) : FEffectiveUnitData{};
    Text(Profile,TEXT("Text_UnitName"),Row?Row->UnitName:NSLOCTEXT("Recruitment","NoUnits","Немає доступних бійців"));
    const FName Stats[]={TEXT("Text_Leadership"),TEXT("Text_Attack"),TEXT("Text_Defence"),TEXT("Text_Initiative"),TEXT("Text_Speed"),TEXT("Text_Health"),TEXT("Text_Penetration")};
    const int32 Values[]={Row?Row->Leadership:0,EffectiveData.AttackRating,Row?Row->DefenseRating:0,Row?Row->Initiative:0,Row?Row->Speed:0,Row?Row->MaxHealth:0,Row?Row->ArmorPenetration:0};
    for(int32 Index=0;Index<UE_ARRAY_COUNT(Stats);++Index)Text(Profile,Stats[Index],Row?Number(Values[Index]):FText::FromString(TEXT("—")));
    Text(Profile,TEXT("Text_Damage"),Row?FText::Format(NSLOCTEXT("Recruitment","Damage","{0}–{1}"),Number(Row->MinDamage),Number(Row->MaxDamage)):FText::FromString(TEXT("—")));
    Text(Profile,TEXT("Text_SquadCapacity"),FText::Format(NSLOCTEXT("Recruitment","Capacity","Місткість загону: {0} / {1}"),Number(Quote.OwnedCount),Number(Quote.Capacity)));
    if(auto* Image=Find<UImage>(Profile,TEXT("Image_UnitPortrait")))Image->SetBrushFromTexture(EffectiveData.Portrait?EffectiveData.Portrait:FallbackPortrait.Get());
}
