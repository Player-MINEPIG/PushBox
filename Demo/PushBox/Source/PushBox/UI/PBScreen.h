#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PBScreen.generated.h"

UCLASS()
class PUSHBOX_API UPBScreen : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly,BlueprintReadWrite,Category="Palette") FLinearColor PanelFill=FLinearColor(.012,.029,.046);
    UPROPERTY(EditDefaultsOnly,BlueprintReadWrite,Category="Palette") FLinearColor PlayerColor=FLinearColor(.15,.95,1);
    UPROPERTY(EditDefaultsOnly,BlueprintReadWrite,Category="Palette") FLinearColor ExitColor=FLinearColor(1,.61,.08);
    void BeginFrame(FVector2D Extent,float Units);
    void FinishFrame();
    bool Region(FName Name,FVector2D& Position,FVector2D& Size,bool Show=true);
    bool Place(FName Name,FVector2D& Position,FVector2D& Size,bool Show=true);
    void Image(FVector2D Position,FVector2D Size,FLinearColor Tint,UObject* Resource=nullptr,float Angle=0,float U=0,float UW=1);
    void Text(const FString& Value,FVector2D Position,float Size,FLinearColor Tint,FVector2D Alignment);
private:
    template<class T> T* Acquire(TArray<T*>& Pool,int32& Count);
    // The widget tree owns all pooled children.
    TArray<class UImage*> Images;
    TArray<class UTextBlock*> Labels;
    UPROPERTY(Transient) TObjectPtr<class UTextBlock> SampleStyle;
    TSet<class UWidget*> Managed;
    TSet<class UWidget*> VisibleThisFrame;
    FVector2D Extent=FVector2D::ZeroVector;
    float Units=1;
    int32 UsedImages=0,UsedLabels=0,Layer=0;
};
