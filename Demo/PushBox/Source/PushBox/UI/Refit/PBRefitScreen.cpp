#include "UI/PBHUD.h"
#include "Player/PBBox.h"
#include "UI/PBScreen.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"

namespace
{
    const FLinearColor Accent(.17,.84,.90),Steel(.11,.27,.33),Subtle(.52,.68,.73);
}

FVector2D APBHUD::RefitScreen(FVector WorldPoint)
{
    const FVector Screen=Project(WorldPoint);
    return FVector2D(Screen.X,Screen.Y)/Scale;
}

void APBHUD::MarkRefitFace(const APBBox& Box,int32 Face,FLinearColor Tint)
{
    const FVector Normal=APBBox::Normal(Face);
    const FVector Across=FMath::Abs(Normal.Z)>.5 ? FVector::ForwardVector : FVector::CrossProduct(FVector::UpVector,Normal);
    const FVector Along=FVector::CrossProduct(Normal,Across);
    const FVector Center=Normal*45.3;
    FVector2D P[4];
    int32 I=0;
    for (FVector2D Corner : {FVector2D(-1,-1),FVector2D(1,-1),FVector2D(1,1),FVector2D(-1,1)})
        P[I++]=RefitScreen(Box.RefitPoint(Center+32.*(Across*Corner.X+Along*Corner.Y)));
    for (I=0;I<4;++I)
    {
        Line(P[I],P[(I+1)%4],Tint,1.4);
        Line(P[I],FMath::Lerp(P[I],P[(I+1)%4],.24),Tint,4);
    }
    const FVector2D Dot=RefitScreen(Box.RefitPoint(Center));
    Rect(Dot.X-3,Dot.Y-3,6,6,Tint);
}

void APBHUD::RefitMap(const APBBox& Box)
{
    const APBRoom& Room=*Box.Floor();
    const bool Large=Station.bMap;
    FVector2D P,S;
    if (!ActivePage->Region(TEXT("Slot_Map"),P,S,!Large)) return;
    if (Large)
    {
        Rect(0,0,Width,Height,FLinearColor(0,0,0,.76));
        S={Width*.78,Height*.86};
        P=(FVector2D(Width,Height)-S)*.5;
    }
    if (Large) ActivePage->Panel(P,S,Steel,false,false);
    Hit(P.X,P.Y,S.X,S.Y,EAction::Map);
    const FVector2D Center=P+S*.5-FVector2D(0,11);
    const float Font=Large ? 1.1f : .78f;
    Label(TEXT("北"),Center.X,P.Y+13,Font,Accent,true);
    Label(TEXT("南"),Center.X,P.Y+S.Y-35,Font,Subtle,true);
    Label(TEXT("西"),P.X+23,Center.Y,Font,Subtle,true);
    Label(TEXT("东"),P.X+S.X-23,Center.Y,Font,Subtle,true);
    if (Large)
    {
        Label(TEXT("◆ 当前位置"),Center.X-155,P.Y+S.Y-14,.9,ActivePage->PlayerColor,true);
        Label(TEXT("■ 出口"),Center.X-35,P.Y+S.Y-14,.9,ActivePage->ExitColor,true);
    }
    Label(Large ? TEXT("点击或 Esc 收起") : TEXT("点击放大"),Center.X+(Large ? 115 : 0),P.Y+S.Y-14,.8,Subtle,true);

    // In world space -Y is north and +X is east.
    FBox2D Bounds(ForceInit);
    for (const auto& Pair:Room.MapTiles()) Bounds+=FVector2D(Pair.Key.X,Pair.Key.Y);
    if (!Bounds.bIsValid) return;
    const FVector2D Cells=Bounds.GetSize()+FVector2D(1,1);
    const double Pitch=FMath::Min((S.X-68)/Cells.X,(S.Y-68)/Cells.Y);
    if (Pitch<=0) return;
    const double Side=Pitch*.9;
    for (const auto& Pair:Room.MapTiles())
    {
        const FVector2D At=Center+(FVector2D(Pair.Key.X,Pair.Key.Y)-Bounds.GetCenter())*Pitch;
        const APBTile* Tile=Pair.Value;
        const FLinearColor Color=Tile==Room.ExitTile ? ActivePage->ExitColor :
            (Tile->Surface ? Tile->Surface->Color : Steel);
        Rect(At.X-Side*.5,At.Y-Side*.5,Side,Side,Color);
        if (Room.bLayered && Side>15.)
            Label(FString::FromInt(Pair.Key.Z),At.X,At.Y-Side*.26,FMath::Min(.95,Side/36.),
                  Color.GetLuminance()>.35 ? FLinearColor::Black : FLinearColor::White,true);
    }
    const FVector2D Here=Center+(FVector2D(APBRoom::Grid(Box.GetActorLocation()))-Bounds.GetCenter())*Pitch;
    const double Marker=FMath::Clamp(Pitch*.46,5.,22.);
    ActivePage->Image(Here-FVector2D(Marker+3,Marker+3)*.5,{Marker+3,Marker+3},FLinearColor::Black,nullptr,45);
    ActivePage->Image(Here-FVector2D(Marker,Marker)*.5,{Marker,Marker},ActivePage->PlayerColor,nullptr,45);
}

void APBHUD::Refit(const APBBox& Box)
{
    if (Station.Flight<.12f) return;
    FVector2D P,S;
    ActivePage->Place(TEXT("Slot_Heading"),P,S);
    if (Station.bClosing) return;
    RefitMap(Box);
    if (Station.bMap) return;
    if (!Station.bChoosing)
        Control(TEXT("Slot_Done"),EAction::ExitRefit);

    if (Station.bChoosing) RefitPicker(Box);
    else if (Station.Focus==0 && Station.Flight>.55f)
    {
        const FVector2D Center=RefitScreen(Box.RefitPoint(FVector::ZeroVector));
        const int32 Target=Teaching(Box) ? WestFace(Box) : INDEX_NONE;
        for (int32 Face=0;Face<6;++Face)
        {
            const int32 Item=Box.Inventory()->OnFace(Face);
            const UPBModule* Spec=Item>=0 ? Box.Inventory()->Items()[Item].Spec() : nullptr;
            const auto Tint=Face==Target ? Accent : Spec ? Spec->Style().Color : Steel;
            const FVector2D Seat=RefitScreen(Box.RefitPoint(APBBox::Normal(Face)*45.));
            const FVector2D Part=RefitScreen(Box.RefitSocket(Face));
            const FVector2D Out=(Part-Center).GetSafeNormal();
            Line(Seat,Part-Out*22,Tint,1);
            if (Station.Flight<.95f) continue;
            const bool Vertical=FMath::Abs(Box.FaceNormal(Face).Z)>.5;
            FVector2D Tag=Part+(Vertical ? FVector2D(0,Out.Y>0 ? 44 : -44) : FVector2D(Out.X>0 ? 90 : -90,0));
            Tag.Y=FMath::Clamp(Tag.Y,70.,double(Height)-67.);
            Line(Part+Out*23,Tag,Tint);
            Panel(Tag.X-62,Tag.Y-16,124,32,Tint);
            Label(Box.FaceName(Face)+TEXT("面 · ")+(Spec ? Spec->Label.ToString() : TEXT("空槽")),
                  Tag.X,Tag.Y,.86,Spec || Face==Target ? Tint : Subtle,true);
            Hit(Tag.X-62,Tag.Y-16,124,32,EAction::PickFace,Face,true);
            Hit(Part.X-43,Part.Y-35,86,70,EAction::PickFace,Face);
        }
        if (Target==INDEX_NONE) ActivePage->Place(TEXT("Slot_Help"),P,S);
        else
        {
            const bool Ready=Box.Inventory()->OnFace(Target)!=INDEX_NONE;
            if (Ready) Highlight(EAction::ExitRefit);
            else Highlight(EAction::PickFace,Target);
            Label(Ready ? TEXT("3 / 4    推进器已装好。点击「完成改装」")
                        : TEXT("3 / 4    点击西面。朝西喷气，方块就会向东移动"),
                  Width*.5,Height-27,1,Accent,true);
        }
    }
    float MX,MY;
    auto* PC=GetOwningPlayerController();
    if (!PC || !PC->GetMousePosition(MX,MY)) return;
    const FVector2D Mouse(MX,MY);
    int32 Hover=INDEX_NONE;
    for (const auto& Button:Buttons)
    {
        if (!Button.Contains(Mouse)) continue;
        if (Button.Action==EAction::Map) return;
        if (Button.Action==EAction::PickFace) Hover=Button.Value;
        if (Button.Action==EAction::PickItem)
        {
            const int32 Id=FPBRefitSession::ItemAt(Button.Value,Box.Inventory()->Items().Num()+1);
            if (Id!=INDEX_NONE) Hover=Box.Inventory()->Items()[Id].Face;
        }
        break;
    }
    if (Hover==INDEX_NONE && Station.bChoosing && !Station.Picker.IsInsideOrOn(Mouse))
    {
        FVector Origin,Ray;
        if (PC->DeprojectScreenPositionToWorld(MX,MY,Origin,Ray))
            Hover=Box.RefitFaceHit(Origin,Ray);
    }
    if (Hover>=0)
    {
        const int32 Item=Box.Inventory()->OnFace(Hover);
        MarkRefitFace(Box,Hover,Item>=0 ? Box.Inventory()->Items()[Item].Spec()->Style().Color : Accent);
    }
}

void APBHUD::RefitPicker(const APBBox& Box)
{
    const auto& Items=Box.Inventory()->Items();
    const int32 Count=Items.Num()+1;
    const bool Row=Station.bHorizontal;
    const float W=Row ? 392.f : 202.f;
    const float H=Row ? 119.f : 282.f;
    const float Opening=FMath::SmoothStep(0.f,.92f,Station.Focus);
    const float Slide=(1-Opening)*(Row ? H+35 : W+35)*(Station.bLeading ? -1 : 1);
    const float X=Row ? (Width-W)*.5f : (Station.bLeading ? Width*.16f-W*.5f : Width*.84f-W*.5f)+Slide;
    const float Y=Row ? (Station.bLeading ? 57.f : Height-H-57.f)+Slide : (Height-H)*.5f;
    Panel(X,Y,W,H,Steel);
    Station.Picker=FBox2D(FVector2D(X,Y)*Scale,FVector2D(X+W,Y+H)*Scale);
    Label(Box.FaceName(Station.Face)+TEXT("面装配"),X+W*.5,Y+19,1,Accent,true);
    const FVector2D Center(X+W*.5,Y+(Row ? 72.f : H*.5f));
    const float CW=Row ? 116.f : W-44, CH=Row ? 66.f : 62.f;
    Panel(Center.X-CW*.5,Center.Y-CH*.5,CW,CH,Accent,true);
    Rect(Center.X-CW*.5+18,Center.Y+CH*.5-5,CW-36,2,Accent);

    const int32 Middle=FMath::RoundToInt(Station.Scroll);
    for (int32 Slot=Middle-1;Slot<=Middle+1;++Slot)
    {
        if (Count<3 && (Slot<0 || Slot>=Count)) continue;
        const float Offset=Slot-Station.Scroll;
        const float Size=1.f-FMath::SmoothStep(1.f,1.5f,FMath::Abs(Offset));
        if (Size<.08f) continue;
        const FVector2D At=Center+(Row ? FVector2D(1,0) : FVector2D(0,1))*Offset*Station.Stride();
        const int32 Id=FPBRefitSession::ItemAt(Slot,Count);
        const auto* Spec=Id>=0 ? Items[Id].Spec() : nullptr;
        const float IconX=At.X+(-CW*.5f+9)*Size;
        if (Spec) Sprite(Spec->Sprite,IconX,At.Y-20*Size,40*Size);
        else Line({IconX+9*Size,At.Y},{IconX+29*Size,At.Y},Subtle,2*Size);
        const float LabelX=At.X+21*Size;
        Label(Spec ? Spec->Label.ToString() : TEXT("空槽"),LabelX,At.Y-6*Size,.85*Size,FLinearColor::White,true);
        Label(Spec ? Box.FaceName(Items[Id].Face) : TEXT("卸下"),LabelX,At.Y+13*Size,.74*Size,Subtle,true);
        Hit(At.X-CW*Size*.5,At.Y-CH*Size*.5,CW*Size,CH*Size,EAction::PickItem,Slot);
    }
    if (Teaching(Box))
    {
        const bool West=Station.Face==WestFace(Box);
        const bool Selected=Station.Choice!=INDEX_NONE;
        if (West && !Selected) Highlight(EAction::PickItem,1);
        const TCHAR* Hint=!West ? TEXT("按 Esc 返回，再选择西面")
            : !Selected ? TEXT("3 / 4    点击推进器，或用滚轮把它移到选框中")
            : TEXT("3 / 4    已选中推进器。按回车或点击面板外确认安装");
        Label(Hint,Width*.5,Height-27,1,Accent,true);
    }
    else Label(Row ? TEXT("A / D 或横向拖动切换    ·    点击面板外装配并返回") :
                TEXT("W / S 或纵向拖动切换    ·    点击面板外装配并返回"),
          Width*.5,Height-27,.92,Subtle,true);
    if (Station.Choice>=0 && Items[Station.Choice].Spec()->IsA<UPBRoller>())
    {
        Button(Width*.5-183,Height-226,82,32,TEXT("Q 转轴"),EAction::Align,-1);
        Label(TEXT("滚向 ")+Box.RollerHeading(Station.Face,Station.MountTurns),Width*.5,Height-210,1,Accent,true);
        Button(Width*.5+101,Height-226,82,32,TEXT("E 转轴"),EAction::Align,1);
    }
}

