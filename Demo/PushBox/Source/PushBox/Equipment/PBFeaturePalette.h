#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "PBFeaturePalette.generated.h"

USTRUCT()
struct FPBFeatureStyle
{
    GENERATED_BODY()
    UPROPERTY() FName Id;
    UPROPERTY() FString Label;
    UPROPERTY() FLinearColor Color = FLinearColor(.45f,.58f,.65f);
};

UCLASS(Config=Game)
class PUSHBOX_API UPBFeaturePalette : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Config) TArray<FPBFeatureStyle> Features;
    static const FPBFeatureStyle& Find(FName Id)
    {
        const auto* Found = GetDefault<UPBFeaturePalette>()->Features.FindByPredicate(
            [Id](const FPBFeatureStyle& Style){ return Style.Id==Id; });
        static const FPBFeatureStyle Fallback;
        return Found ? *Found : Fallback;
    }
};

