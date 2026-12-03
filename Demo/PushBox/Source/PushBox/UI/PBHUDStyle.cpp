#include "UI/PBHUD.h"
#include "UI/PBScreen.h"

void APBHUD::Panel(float X,float Y,float W,float H,FLinearColor Border,bool bLit)
{
    Rect(X,Y,W,H,Border);
    Rect(X+2,Y+2,W-4,H-4,bLit ? FMath::Lerp(ActivePage->PanelFill,Border,.22f) : ActivePage->PanelFill);
    Rect(X+6,Y+4,FMath::Min(W*.24f,48.f),1.5f,Border);
}

bool APBHUD::FButton::Contains(FVector2D Pixel) const
{
    return Bounds.IsInsideOrOn(Pixel);
}

void APBHUD::Hit(float X,float Y,float W,float H,EAction Action,int32 Value,bool)
{
    Buttons.Add({FBox2D(FVector2D(X,Y)*Scale,FVector2D(X+W,Y+H)*Scale),Action,Value});
}

void APBHUD::Label(const FString& Text,float X,float Y,float Size,FLinearColor Color,bool Centered,bool CenterY)
{
    if (!Text.IsEmpty()) ActivePage->Text(Text,{X,Y},Size,Color,{Centered ? .5 : 0.,Centered || CenterY ? .5 : 0.});
}
