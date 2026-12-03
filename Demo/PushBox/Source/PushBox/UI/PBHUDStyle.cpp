#include "UI/PBHUD.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace
{
    float PanelSlant(float H) { return FMath::Min(17.f,.26f*H); }

    void Plate(UCanvas& Canvas, FVector2D P, FVector2D Size, float Slant,
               FLinearColor Upper, FLinearColor Lower)
    {
        const FVector2D TL=P+FVector2D(Slant,0);
        const FVector2D TR=P+FVector2D(Size.X,0);
        const FVector2D BR=P+Size-FVector2D(Slant,0);
        const FVector2D BL=P+FVector2D(0,Size.Y);
        FCanvasUVTri A,B;
        A.V0_Pos=TL; A.V1_Pos=TR; A.V2_Pos=BR;
        A.V0_Color=A.V1_Color=Upper; A.V2_Color=Lower;
        B.V0_Pos=TL; B.V1_Pos=BR; B.V2_Pos=BL;
        B.V0_Color=Upper; B.V1_Color=B.V2_Color=Lower;
        Canvas.K2_DrawTriangle(nullptr,{A,B});
    }
}

void APBHUD::Panel(float X,float Y,float W,float H,FLinearColor Border,bool bLit)
{
    const FVector2D Origin=FVector2D(X,Y)*Scale, Size=FVector2D(W,H)*Scale;
    const float Slant=PanelSlant(H)*Scale;
    const FLinearColor Recess(.006,.014,.026), Face(.018,.044,.063);
    Plate(*Canvas,Origin+FVector2D(0,3)*Scale,Size,Slant,Recess,FLinearColor(.002,.005,.01));
    Plate(*Canvas,Origin,Size,Slant,Border,FLinearColor::LerpUsingHSV(Recess,Border,.46));
    Plate(*Canvas,Origin+FVector2D(2,2)*Scale,Size-FVector2D(4,4)*Scale,Slant,
          bLit ? FMath::Lerp(Face,Border,.22f) : Face,bLit ? FMath::Lerp(Recess,Border,.06f) : Recess);
    const float S=Slant/Scale;
    Line({X+S+4,Y+4},{X+S+FMath::Min(W*.24f,48.f),Y+4},Border,1.5);
    Line({X+W-S-22,Y+H-4},{X+W-S-5,Y+H-4},Border);
}

bool APBHUD::FButton::Contains(FVector2D Pixel) const
{
    if (!Bounds.IsInsideOrOn(Pixel)) return false;
    const double HeightFraction=(Pixel.Y-Bounds.Min.Y)/Bounds.GetSize().Y;
    return Pixel.X>=Bounds.Min.X+Slant*(1.-HeightFraction) && Pixel.X<=Bounds.Max.X-Slant*HeightFraction;
}

void APBHUD::Hit(float X,float Y,float W,float H,EAction Action,int32 Value,bool Framed)
{
    Buttons.Add({FBox2D(FVector2D(X,Y)*Scale,FVector2D(X+W,Y+H)*Scale),Action,Value,
                 Framed ? PanelSlant(H)*Scale : 0.f});
}

void APBHUD::Label(const FString& Text,float X,float Y,float Size,FLinearColor Color,bool Centered,bool CenterY)
{
    if (Text.IsEmpty()) return;
    // Canvas text applies its DPI factor internally. Request glyphs at the actual
    // destination size, and leave their texture quads at unit scale.
    const float DPI=Canvas->Canvas->GetDPIScale();
    FSlateFontInfo Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
    Font.Size=FMath::Max(1.f,12.5f*Size*Scale/DPI);
    const FVector2D Pixel(FMath::RoundToDouble(X*Scale),FMath::RoundToDouble(Y*Scale));
    FCanvasTextItem Item(Pixel/DPI,FText::FromString(Text),Font,Color);
    Item.bCentreX=Centered;
    Item.bCentreY=Centered || CenterY;
    Canvas->DrawItem(Item);
}

