#include "UI/PBScreen.h"
#include "UI/PBPlate.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UPBScreen::BeginFrame(FVector2D InExtent,float InUnits)
{
    if (Managed.IsEmpty())
        for (UWidget* W:CastChecked<UCanvasPanel>(GetRootWidget())->GetAllChildren())
            if (W->GetName().StartsWith(TEXT("Slot_"))) Managed.Add(W);
    if (!SampleStyle) SampleStyle=Cast<UTextBlock>(GetWidgetFromName(TEXT("BodyStyle")));
    if (!Extent.Equals(InExtent,.001)) SetDesiredSizeInViewport(InExtent);
    if (!FMath::IsNearlyEqual(Units,InUnits)) SetRenderScale({InUnits,InUnits});
    Extent=InExtent;
    Units=InUnits;
    UsedPanels=UsedImages=UsedLabels=Layer=0;
    VisibleThisFrame.Reset();
}

void UPBScreen::FinishFrame()
{
    for (int32 I=UsedPanels;I<Panels.Num();++I) Panels[I]->SetVisibility(ESlateVisibility::Collapsed);
    for (int32 I=UsedImages;I<Images.Num();++I) Images[I]->SetVisibility(ESlateVisibility::Collapsed);
    for (int32 I=UsedLabels;I<Labels.Num();++I) Labels[I]->SetVisibility(ESlateVisibility::Collapsed);
    for (UWidget* W:Managed)
        W->SetVisibility(VisibleThisFrame.Contains(W) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

bool UPBScreen::Region(FName Name,FVector2D& Position,FVector2D& Size,bool Show)
{
    // Keep the authored background, replacing only the Designer preview caption.
    if (!Place(Name,Position,Size,Show)) return false;
    const FName Caption(*(TEXT("Text_")+Name.ToString().RightChop(5)));
    if (UWidget* Preview=GetWidgetFromName(Caption)) Preview->SetVisibility(ESlateVisibility::Collapsed);
    return true;
}

bool UPBScreen::Place(FName Name,FVector2D& Position,FVector2D& Size,bool Show)
{
    UWidget* W=GetWidgetFromName(Name);
    auto* S=W ? Cast<UCanvasPanelSlot>(W->Slot) : nullptr;
    if (!S) return false;
    Managed.Add(W);
    Size=S->GetSize();
    Position=Extent*S->GetAnchors().Minimum+S->GetPosition()-Size*S->GetAlignment();
    if (Show)
    {
        VisibleThisFrame.Add(W);
        if (S->GetZOrder()!=Layer) S->SetZOrder(Layer);
        ++Layer;
    }
    return true;
}

template<class T> T* UPBScreen::Acquire(TArray<T*>& Pool,int32& Count)
{
    if (Count==Pool.Num())
    {
        T* W=WidgetTree->ConstructWidget<T>();
        CastChecked<UCanvasPanel>(GetRootWidget())->AddChildToCanvas(W);
        Pool.Add(W);
    }
    T* W=Pool[Count++];
    W->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* S=CastChecked<UCanvasPanelSlot>(W->Slot);
    if (S->GetZOrder()!=Layer) S->SetZOrder(Layer);
    ++Layer;
    return W;
}

void UPBScreen::Panel(FVector2D Position,FVector2D Size,FLinearColor Edge,bool Lit,bool AllowAngle)
{
    auto* W=Acquire(Panels,UsedPanels);
    auto* S=CastChecked<UCanvasPanelSlot>(W->Slot);
    if (S->GetPosition()!=Position) S->SetPosition(Position);
    if (S->GetSize()!=Size) S->SetSize(Size);
    if (W->Background.GetResourceObject()!=PanelBrush.GetResourceObject())
    {
        W->SetBrush(PanelBrush);
        W->SynchronizeProperties();
    }
    const bool Angled=bAngledPanels && AllowAngle;
    if (W->bAngled!=Angled)
    {
        W->bAngled=Angled;
        W->InvalidateLayoutAndVolatility();
    }
    W->Style(Edge,PanelFill,Lit);
}

void UPBScreen::Image(FVector2D Position,FVector2D Size,FLinearColor Tint,UObject* Resource,float Angle,float U,float UW,float ShearX)
{
    auto* W=Acquire(Images,UsedImages);
    auto* S=CastChecked<UCanvasPanelSlot>(W->Slot);
    if (S->GetPosition()!=Position) S->SetPosition(Position);
    if (S->GetSize()!=Size) S->SetSize(Size);
    FSlateBrush Brush;
    Brush.SetResourceObject(Resource);
    if (UW!=1) Brush.SetUVRegion(FBox2f(FVector2f(U,0),FVector2f(U+UW,1)));
    W->SetBrush(Brush);
    W->SetColorAndOpacity(Tint);
    W->SetRenderTransformAngle(Angle);
    W->SetRenderShear({ShearX,0});
}

// Draw a projected face with one pooled image. A and B are its half edges.
void UPBScreen::Face(FVector2D Center,FVector2D A,FVector2D B,FLinearColor Tint)
{
    const double Cross=A.X*B.Y-A.Y*B.X;
    const double Length=A.Size();
    if (FMath::Abs(Cross)<.01) return;
    const FVector2D Size(2*Length,2*FMath::Abs(Cross)/Length);
    const double Shear=FMath::Atan(FVector2D::DotProduct(A,B)/Cross);
    Image(Center-Size*.5,Size,Tint,nullptr,FMath::RadiansToDegrees(FMath::Atan2(A.Y,A.X)),
        0,1,FMath::RadiansToDegrees(Shear));
}

void UPBScreen::Text(const FString& Value,FVector2D Position,float Size,FLinearColor Tint,FVector2D Alignment)
{
    auto* W=Acquire(Labels,UsedLabels);
    auto* S=CastChecked<UCanvasPanelSlot>(W->Slot);
    if (!S->GetAutoSize()) S->SetAutoSize(true);
    if (S->GetPosition()!=Position) S->SetPosition(Position);
    if (S->GetAlignment()!=Alignment) S->SetAlignment(Alignment);
    auto* Sample=SampleStyle.Get();
    auto Font=Sample ? Sample->GetFont() : W->GetFont();
    Font.Size=FMath::Max(1,FMath::RoundToInt((Sample ? Font.Size : 14)*Size));
    if (!(W->GetFont()==Font)) W->SetFont(Font);
    W->SetColorAndOpacity(Tint);
    if (W->GetText().ToString()!=Value) W->SetText(FText::FromString(Value));
}
