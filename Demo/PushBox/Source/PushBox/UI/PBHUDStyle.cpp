#include "UI/PBHUD.h"
#include "UI/PBScreen.h"
#include "UI/PBPlate.h"

void APBHUD::Panel(float X,float Y,float W,float H,FLinearColor Border,bool bLit)
{
    ActivePage->Panel({X,Y},{W,H},Border,bLit);
}

bool APBHUD::FButton::Contains(FVector2D Pixel) const
{
    if (!Bounds.IsInsideOrOn(Pixel)) return false;
    if (Slant<=0) return true;
    const double Fraction=(Pixel.Y-Bounds.Min.Y)/Bounds.GetSize().Y;
    return Pixel.X>=Bounds.Min.X+Slant*(1.-Fraction) && Pixel.X<=Bounds.Max.X-Slant*Fraction;
}

void APBHUD::Hit(float X,float Y,float W,float H,EAction Action,int32 Value,bool Framed)
{
    Buttons.Add({FBox2D(FVector2D(X,Y)*Scale,FVector2D(X+W,Y+H)*Scale),Action,Value,
                 Framed && ActivePage->bAngledPanels && !ActivePage->PanelBrush.GetResourceObject() ? UPBPlate::Slant(H)*Scale : 0.f});
}

void APBHUD::Label(const FString& Text,float X,float Y,float Size,FLinearColor Color,bool Centered,bool CenterY)
{
    if (!Text.IsEmpty()) ActivePage->Text(Text,{X,Y},Size,Color,{Centered ? .5 : 0.,Centered || CenterY ? .5 : 0.});
}
