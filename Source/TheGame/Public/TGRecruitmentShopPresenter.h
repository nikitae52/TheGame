#pragma once

#include "CoreMinimal.h"
#include "TGHeroStateSubsystem.h"
#include "TGRecruitmentShopPresenter.generated.h"

class UUserWidget;
class ATGRecruiter;
class UTexture2D;
class UTGQuestSubsystem;

/** Adapts the three existing shop rows to the current seller and campaign. No designer values are rules. */
UCLASS(BlueprintType)
class THEGAME_API UTGRecruitmentShopPresenter : public UObject
{
    GENERATED_BODY()
public:
    bool Initialize(UUserWidget* Shop,APlayerController* Buyer,ATGRecruiter* Recruiter);
    void Shutdown();
    UFUNCTION(BlueprintCallable, Category="Recruitment") void SelectOffer(int32 Index);
    UFUNCTION(BlueprintCallable, Category="Recruitment") void IncreaseQuantity();
    UFUNCTION(BlueprintCallable, Category="Recruitment") void DecreaseQuantity();
    UFUNCTION(BlueprintCallable, Category="Recruitment") void SelectMax();
    UFUNCTION(BlueprintCallable, Category="Recruitment") void Recruit();
    UFUNCTION(BlueprintPure, Category="Recruitment") FName GetSelectedUnitId() const;
    UFUNCTION(BlueprintPure, Category="Recruitment") int32 GetQuantity() const {return Quantity;}
    UFUNCTION(BlueprintPure, Category="Recruitment") int32 GetMaxQuantity() const {return MaxQuantity;}
    UFUNCTION(BlueprintPure, Category="Recruitment") ETGHeroStateResult GetLastResult() const {return LastResult;}
    bool IsForRecruiter(const ATGRecruiter* Recruiter) const;
private:
    TWeakObjectPtr<UUserWidget> View;
    TWeakObjectPtr<APlayerController> Owner;
    TWeakObjectPtr<ATGRecruiter> Seller;
    TWeakObjectPtr<UTGHeroStateSubsystem> State;
    TWeakObjectPtr<UTGQuestSubsystem> Quests;
    UPROPERTY() TObjectPtr<UTexture2D> FallbackPortrait;
    UPROPERTY() TMap<FName,TObjectPtr<UTexture2D>> MiniPortraits;
    int32 SelectedIndex=INDEX_NONE,Quantity=0,MaxQuantity=0;
    ETGHeroStateResult LastResult=ETGHeroStateResult::Success;
    UFUNCTION() void Refresh();
    UFUNCTION() void SelectFirst();
    UFUNCTION() void SelectSecond();
    UFUNCTION() void SelectThird();
    void RefreshView(bool bResetQuantity);
};
