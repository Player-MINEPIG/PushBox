#pragma once
#include "CoreMinimal.h"
#include "Components/Border.h"
#include "PBPlate.generated.h"

/** Leave Brush / Image empty for the original angled frame, or assign a texture or UI material. */
UCLASS(DisplayName="PushBox Panel")
class PUSHBOX_API UPBPlate : public UBorder
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Frame") bool bFrame=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Frame") bool bLit=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Frame") FLinearColor Edge=FLinearColor(.067,.19,.25);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Frame") FLinearColor Face=FLinearColor(.018,.044,.063);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Frame") FLinearColor Recess=FLinearColor(.006,.014,.026);

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Frame") bool bAngled=true;
    float Cut(float Height) const { return bAngled && UsesFrame() ? Slant(Height) : 0.f; }
    static float Slant(float Height) { return FMath::Min(17.f,.26f*Height); }
    bool UsesFrame() const { return bFrame && !Background.GetResourceObject(); }
    void Style(FLinearColor InEdge,FLinearColor InFace,bool Lit);
    virtual void SynchronizeProperties() override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};
