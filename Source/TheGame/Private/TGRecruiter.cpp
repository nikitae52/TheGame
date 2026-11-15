#include "TGRecruiter.h"

ATGRecruiter::ATGRecruiter()
{
    FTGRecruitmentOffer Archer;Archer.UnitId=TEXT("Human_Archer");Archer.UnitPrice=40;
    FTGRecruitmentOffer Guard;Guard.UnitId=TEXT("Human_Guard");Guard.UnitPrice=60;
    FTGRecruitmentOffer Peasant;Peasant.UnitId=TEXT("Human_Peasant");Peasant.UnitPrice=25;
    Offers={Archer,Guard,Peasant};
}
