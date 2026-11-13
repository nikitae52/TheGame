#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TGQuestJournalReview.generated.h"
class UWidget;
/** Editor verification helpers: never run from production widgets. */
UCLASS()
class THEGAME_API UTGQuestJournalReview : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static bool PrepareWidgetBlueprint(UObject* Asset);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static bool StartPreviewPIE(int32 Width=1920,int32 Height=1080);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static void StopPreviewPIE();
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static bool ResizePreview(UWidget* Target,int32 Width,int32 Height);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static FString Pointer(UWidget* Target,float X,float Y,const FString& Action,float WheelDelta=0.f);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static bool Key(const FString& Name,bool bDown=true,bool bShift=false);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static bool Screenshot(UWidget* Target,const FString& Filename);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static FString InputPolicy(APlayerController* PC);
    UFUNCTION(BlueprintCallable,Category="Quest Journal|Review") static FVector4 Bounds(UWidget* Target);
};
