#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGRecruiter.generated.h"

USTRUCT(BlueprintType)
struct THEGAME_API FTGRecruitmentOffer
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName UnitId;
    /** Price per soldier, read by the transaction from this actor, never supplied by the UI. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int64 UnitPrice = 1;
};

/** Data base for the existing BP_RecruiterNPC. Its mesh, prompt and overlap remain in Blueprint. */
UCLASS()
class THEGAME_API ATGRecruiter : public AActor
{
    GENERATED_BODY()
public:
    ATGRecruiter();
    /** The current shop has three rows. Soldier stock is unlimited for this prototype. */
    UPROPERTY(EditAnywhere, EditFixedSize, BlueprintReadOnly, Category="Recruitment")
    TArray<FTGRecruitmentOffer> Offers;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recruitment") bool bTradingEnabled = true;
};
