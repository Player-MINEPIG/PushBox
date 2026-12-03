#include "UI/PBHUD.h"
#include "UI/Archive/PBArchivePreview.h"
#include "Player/PBBox.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"

void APBHUD::Rail(UTexture2D* Strip,float X,float Y,float W,float H)
{
    if (!Strip) return;
    const float Cap=FMath::Min(W*.19f,H*1.7f);
    auto DrawPart=[&](float Left,float Span,float U,float UW) {
        DrawTexture(Strip,Left*Scale,Y*Scale,Span*Scale,H*Scale,U,0,UW,1,FLinearColor::White,BLEND_Opaque);
    };
    const float Post=FMath::Min(14.f,W*.15f);
    DrawPart(X+Post,W-Post-Cap,.059,.792);
    DrawPart(X+W-Cap,Cap,.91,.09);
    // The cap and upright share a machined outside edge and a continuous highlight.
    Rect(X,Y,Post,H,FLinearColor(.044,.13,.19));
    Rect(X+3,Y,3,H,FLinearColor(.23,.82,.85));
    Rect(X+Post-2,Y,2,H,FLinearColor(.082,.24,.29));
}

void APBHUD::OpenArchive()
{
    const auto* Box=Cast<APBBox>(GetOwningPawn());
    OpenTileArchive(Box ? Box->TileHere() : nullptr);
}

const FPBTileEntry* APBHUD::ViewedTile() const
{
    return Overlay==EOverlay::Archive && GroupIndex==0 && Surfaces.IsValidIndex(Entry) ? &Surfaces[Entry] : nullptr;
}

void APBHUD::OpenTileArchive(const APBTile* Tile)
{
    auto* Box=Cast<APBBox>(GetOwningPawn());
    if (!Box || !Box->Floor() || !Box->Floor()->Campaign) return;
    if (IsRefitting())
    {
        Box->DressFaces();
        Box->PresentRefit(0,0,INDEX_NONE);
    }
    const UPBCampaign& Campaign=*Box->Floor()->Campaign;
    Modules.Reset();
    Surfaces.Reset();
    for (const auto& Floor:Campaign.Floors)
    {
        for (const auto& Grant:Floor.ArrivalGrants)
            if (Grant.Module) Modules.AddUnique(Grant.Module);
        for (const auto& Grant:Floor.ExitGrants)
            if (Grant.Module) Modules.AddUnique(Grant.Module);
    }
    for (auto Surface:Campaign.SurfaceLibrary)
        if (Surface) Surfaces.AddUnique(FPBTileEntry{Surface});
    // Both overlays can be browsed from floor one, even before encountering one.
    if (auto* Deck=LoadObject<UPBSurface>(nullptr,TEXT("/Game/PushBox/Surfaces/Deck.Deck")))
    {
        Surfaces.AddUnique(FPBTileEntry{Deck,true,false});
        Surfaces.AddUnique(FPBTileEntry{Deck,false,true});
    }
    Entry=0;
    if (Tile && Tile->Surface)
    {
        const auto Selected=FPBTileEntry::From(*Tile);
        // Show the clicked assembly in its overlay slot without counting the substrate twice.
        const int32 OverlayIndex=Surfaces.IndexOfByPredicate([&](const FPBTileEntry& Item)
        {
            return Selected.bSocket ? Item.bSocket : Selected.bRoll && Item.bRoll;
        });
        if (OverlayIndex!=INDEX_NONE)
        {
            Surfaces[OverlayIndex]=Selected;
            Entry=OverlayIndex;
        }
        else Entry=Surfaces.AddUnique(Selected);
    }
    GroupIndex=Surfaces.Num() ? 0 : 1;
    if (Overlay!=EOverlay::Archive)
    {
        Unroll=0;
        ArchiveOrigin=FBox2D(Cassette.Min/Scale,Cassette.Max/Scale);
    }
    Overlay=EOverlay::Archive;
    bClosing=false;
    Buttons.Reset();
    LastDraw=FPlatformTime::Seconds();
    Inspect();
}

void APBHUD::ArchiveGroup(int32 Group)
{
    if (Overlay!=EOverlay::Archive || Group==GroupIndex || Group<0 || Group>1) return;
    GroupIndex=Group;
    Entry=0;
    Inspect();
}

void APBHUD::Page(int32 Delta)
{
    const int32 Count=GroupIndex==0 ? Surfaces.Num() : Modules.Num();
    if (Count<2) return;
    Entry=((Entry+Delta)%Count+Count)%Count;
    Inspect();
}

void APBHUD::Inspect()
{
    if (!FApp::CanEverRender()) return;
    if (!Preview)
        Preview=GetWorld()->SpawnActor<APBArchivePreview>(FVector(240000,240000,15000),FRotator::ZeroRotator);
    if (!Preview) return;
    const auto* Module=GroupIndex==1 && Modules.IsValidIndex(Entry) ? Modules[Entry].GetDefaultObject() : nullptr;
    Preview->Inspect(Module,ViewedTile());
}

void APBHUD::Archive()
{
    const double Now=FPlatformTime::Seconds();
    const float Step=(Now-LastDraw)/.72;
    LastDraw=Now;
    Unroll=FMath::Clamp(Unroll+(bClosing ? -Step : Step),0.f,1.f);
    if (bClosing && Unroll<=0)
    {
        if (Preview) Preview->Destroy();
        Preview=nullptr;
        Overlay=EOverlay::None;
        return;
    }
    const float Across=FMath::SmoothStep(0.f,.48f,Unroll);
    const float Down=FMath::SmoothStep(.44f,1.f,Unroll);
    const float Top=FMath::Lerp(float(ArchiveOrigin.Min.Y),0.f,Down);
    const float X=FMath::Lerp(float(ArchiveOrigin.Min.X),0.f,Across);
    const float Right=FMath::Lerp(float(ArchiveOrigin.Max.X),Width,Across);
    const float W=Right-X,H=FMath::Lerp(float(ArchiveOrigin.GetSize().Y),Height,Down);
    const FLinearColor Screen(.004,.009,.026),Metal(.044,.13,.19),Light(.23,.82,.85),Ink(.78,.85,.87);
    Rect(X,Top,W,H,Screen);
    Rect(X,Top,W,3,Light);
    Rect(X,Top+H-3,W,3,Metal);
    // The travelling spindle reaches the left edge before the flexible screen drops.
    Rect(X,Top,14,H,Metal);
    Rect(X+3,Top,3,H,Light);
    Rect(X+12,Top,2,H,FLinearColor(.082,.24,.29));
    Rect(Right-8,Top,8,H,Metal);
    const float RailH=FMath::Lerp(9.f,21.f,Down);
    Rail(RailTop,X,Top,W,RailH);
    Rail(RailBottom,X,Top+H-RailH,W,RailH);
    if (Unroll<.95f)
    {
        for (float Y=Top+14;Y<Top+H-5;Y+=14) Rect(X+7,Y,5,2,Ink);
        Label(TEXT("地块与组件图鉴"),X+W*.5,Top+H*.5,.94,Light,true);
        return;
    }
    const float Left=49, Divider=Width*.53f, Y0=104, Y1=Height-98;
    Label(TEXT("轨道设施图鉴"),(Left+Divider-18)*.5,49,1.55,Light,true);
    Button(Width-370,29,98,35,TEXT("地块"),EAction::Group,0,GroupIndex==0);
    Button(Width-260,29,98,35,TEXT("组件"),EAction::Group,1,GroupIndex==1);
    // The close control shares the same reverse animation as Escape.
    Button(Width-138,29,95,35,TEXT("收卷"),EAction::CloseArchive);
    Rect(Left,80,Width-Left-42,1,Metal);
    for (float X0=Left;X0<Divider-18;X0+=28) Rect(X0,Y0,1,Y1-Y0,FLinearColor(.029,.075,.091));
    for (float Y=Y0;Y<Y1;Y+=28) Rect(Left,Y,Divider-18-Left,1,FLinearColor(.029,.075,.091));
    Rect(Divider,Y0,1,Y1-Y0,Metal);
    const FVector2D Center((Left+Divider-18)/2,(Y0+Y1)/2);
    const float Radius=FMath::Min((Divider-Left)*.43f,(Y1-Y0)*.44f);
    for (int32 I=0; I<80; ++I)
    {
        const float A=2*PI*I/80,B=2*PI*(I+1)/80;
        Line(Center+Radius*FVector2D(FMath::Cos(A),FMath::Sin(A)),
             Center+Radius*FVector2D(FMath::Cos(B),FMath::Sin(B)),Metal);
    }
    const auto* Surface=ViewedTile();
    const auto* Module=GroupIndex==1 && Modules.IsValidIndex(Entry) ? Modules[Entry].GetDefaultObject() : nullptr;
    if (!Surface && !Module) return;
    const float Size=FMath::Min(Divider-Left-36,Y1-Y0-20);
    if (Preview && Preview->Image())
        DrawMaterial(Preview->Image(),(Left+(Divider-Left-18-Size)/2)*Scale,((Y0+Y1-Size)/2)*Scale,
                     Size*Scale,Size*Scale,0,0,1,1);
    const FLinearColor Tint=Module ? Module->Style().Color : Light;
    const float TX=(Divider+Width-32)*.5,TY=Y0+73;
    Label(Module ? TEXT("组件  /  ")+Module->Style().Label : TEXT("地块"),TX,TY,1,Tint,true);
    Label(Module ? Module->Label.ToString() : Surface->Name(),TX,TY+55,2.15,FLinearColor::White,true);
    Rect(TX-31,TY+102,62,3,Tint);
    TArray<FString> Lines;
    (Module ? Module->Description.ToString() : Surface->Instructions()).ParseIntoArrayLines(Lines,false);
    int32 Rows=0;
    float RowY=TY+146;
    const int32 Chars=FMath::Max(12,FMath::FloorToInt((Width-Divider-84)/21));
    for (const FString& Paragraph:Lines) Rows+=FMath::DivideAndRoundUp(Paragraph.Len(),Chars);
    const float LineHeight=FMath::Min(36.f,(Y1-RowY)/FMath::Max(1,Rows));
    for (const FString& Paragraph:Lines)
        for (int32 Start=0; Start<Paragraph.Len(); Start+=Chars)
        {
            Label(Paragraph.Mid(Start,Chars),TX,RowY,1.12,Ink,true);
            RowY+=LineHeight;
        }
    Rect(Left,Y1+16,Width-Left-42,1,Metal);
    Button(Left,Height-63,99,35,TEXT("上一项"),EAction::Page,-1);
    Label(FString::Printf(TEXT("%02d  /  %02d"),Entry+1,GroupIndex==0 ? Surfaces.Num() : Modules.Num()),Left+162,Height-45.5,1,Light,true);
    Button(Left+224,Height-63,99,35,TEXT("下一项"),EAction::Page,1);
}

