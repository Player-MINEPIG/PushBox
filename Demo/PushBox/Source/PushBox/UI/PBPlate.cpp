#include "UI/PBPlate.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SCompoundWidget.h"

namespace
{
    // One mesh keeps the bevel thickness independent of the panel's aspect ratio.
    class SPBPlate : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SPBPlate) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&,UPBPlate* InOwner,TSharedRef<SWidget> Content)
        {
            Owner=InOwner;
            ChildSlot[Content];
        }

        virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Clip,
            FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const override
        {
            const UPBPlate* Plate=Owner.Get();
            if (Plate && Plate->UsesFrame())
            {
                const FVector2f Size(G.GetLocalSize());
                const float W=Size.X,H=Size.Y,S=UPBPlate::Slant(H);
                const FLinearColor Tint=Style.GetColorAndOpacityTint()*Plate->GetBrushColor();
                const auto& Transform=G.GetAccumulatedRenderTransform();
                TArray<FSlateVertex> Vertices;
                TArray<SlateIndex> Indices;
                Vertices.Reserve(20);
                Indices.Reserve(30);
                auto Quad=[&](float X,float Y,float Width,float Height,float Cut,FLinearColor Top,FLinearColor Bottom)
                {
                    if (Width<=Cut || Height<=0) return;
                    const SlateIndex I=Vertices.Num();
                    auto Vertex=[&](float U,float V,FLinearColor C)
                    {
                        Vertices.Add(FSlateVertex::Make(Transform,FVector2f(U,V),FVector2f(.5f,.5f),(C*Tint).ToFColorSRGB()));
                    };
                    Vertex(X+Cut,Y,Top);
                    Vertex(X+Width,Y,Top);
                    Vertex(X+Width-Cut,Y+Height,Bottom);
                    Vertex(X,Y+Height,Bottom);
                    Indices.Add(I); Indices.Add(I+1); Indices.Add(I+2);
                    Indices.Add(I); Indices.Add(I+2); Indices.Add(I+3);
                };
                const FLinearColor Edge=Plate->Edge,Face=Plate->Face,Recess=Plate->Recess;
                Quad(0,3,W,H,S,Recess,FLinearColor(.002,.005,.01));
                Quad(0,0,W,H,S,Edge,FLinearColor::LerpUsingHSV(Recess,Edge,.46));
                Quad(2,2,W-4,H-4,S,Plate->bLit ? FMath::Lerp(Face,Edge,.22f) : Face,
                     Plate->bLit ? FMath::Lerp(Recess,Edge,.06f) : Recess);
                Quad(S+4,3.25,FMath::Min(W*.24f,48.f)-4,1.5,0,Edge,Edge);
                Quad(W-S-22,H-4.5,17,1,0,Edge,Edge);
                const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
                const auto Handle=FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White,Size,1);
                FSlateDrawElement::MakeCustomVerts(Out,Layer++,Handle,Vertices,Indices,nullptr,0,0);
            }
            return SCompoundWidget::OnPaint(Args,G,Clip,Out,Layer,Style,Enabled);
        }
    private:
        TWeakObjectPtr<UPBPlate> Owner;
    };
}

TSharedRef<SWidget> UPBPlate::RebuildWidget()
{
    return SNew(SPBPlate,this,Super::RebuildWidget());
}

void UPBPlate::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    if (MyBorder.IsValid() && !Background.GetResourceObject())
        MyBorder->SetBorderImage(FCoreStyle::Get().GetBrush("NoBrush"));
    InvalidateLayoutAndVolatility();
}

void UPBPlate::Style(FLinearColor InEdge,FLinearColor InFace,bool Lit)
{
    if (Edge==InEdge && Face==InFace && bLit==Lit) return;
    Edge=InEdge;
    Face=InFace;
    bLit=Lit;
    if (auto Widget=GetCachedWidget()) Widget->Invalidate(EInvalidateWidgetReason::Paint);
}
