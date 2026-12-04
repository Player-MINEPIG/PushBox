#include "UI/PBHUD.h"
#include "UI/PBScreen.h"
#include "UI/Archive/PBArchivePreview.h"
#include "Player/PBBox.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"

void APBHUD::Rail(UTexture2D* Strip,float X,float Y,float W,float H)
{
    if (!Strip) return;
    // Sample only the straight section. Both ends meet the same continuous side posts.
    ActivePage->Image({X,Y},{W,H},FLinearColor::White,Strip,0,.059,.792);
}

void APBHUD::OpenArchive()
{
    const auto* Box=Cast<APBBox>(GetOwningPawn());
    if (Box && Box->Floor() && Teaching(*Box) && Overlay==EOverlay::None)
        bOpenedCatalog=true;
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
    for (const auto& Item:Box->Inventory()->Items()) Modules.AddUnique(Item.Type);
    for (const auto& Pair:Box->Floor()->MapTiles())
        if (Pair.Value->Pickup) Modules.AddUnique(Pair.Value->Pickup);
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
    if (GroupIndex==1 && Delta!=0) bBrowsedModules=true;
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

void APBHUD::Archive(const APBBox& Box)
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
    const float Post=FMath::Min(14.f,W*.15f);
    const float RailH=FMath::Min(H*.5f,FMath::Lerp(9.f,21.f,Down));
    Rail(RailTop,X+Post,Top,W-2*Post,RailH);
    Rail(RailBottom,X+Post,Top+H-RailH,W-2*Post,RailH);
    for (bool LeftSide : {true,false})
    {
        const float Side=LeftSide ? X : Right-Post;
        Rect(Side,Top,Post,H,Metal);
        Rect(Side+(LeftSide ? 3 : Post-6),Top,3,H,Light);
        Rect(Side+(LeftSide ? Post-2 : 0),Top,2,H,FLinearColor(.082,.24,.29));
    }
    if (Unroll<.95f)
    {
        for (float Y=Top+14;Y<Top+H-5;Y+=14) Rect(X+7,Y,5,2,Ink);
        Label(TEXT("地块与组件图鉴"),X+W*.5,Top+H*.5,.94,Light,true);
        return;
    }
    const float Left=42, Divider=Width*.53f, Y0=104, Y1=Height-98;
    Label(TEXT("轨道设施图鉴"),(Left+Divider-18)*.5,49,1.55,Light,true);
    Control(TEXT("Slot_Tiles"),EAction::Group);
    Control(TEXT("Slot_Modules"),EAction::Group,1);
    // The close control shares the same reverse animation as Escape.
    Control(TEXT("Slot_Close"),EAction::CloseArchive);
    Rect(Left,80,Width-2*Left,1,Metal);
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
        ActivePage->Image({Left+(Divider-Left-18-Size)/2,(Y0+Y1-Size)/2},{Size,Size},FLinearColor::White,Preview->Image());
    const FLinearColor Tint=Module ? Module->Style().Color : Light;
    const float TX=(Divider+Width-Left)*.5,TY=Y0+73;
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
    Rect(Left,Y1+16,Width-2*Left,1,Metal);
    Button(Left,Height-63,99,35,TEXT("上一项"),EAction::Page,-1);
    Label(FString::Printf(TEXT("%02d  /  %02d"),Entry+1,GroupIndex==0 ? Surfaces.Num() : Modules.Num()),Left+162,Height-45.5,1,Light,true);
    Button(Left+224,Height-63,99,35,TEXT("下一项"),EAction::Page,1);
    if (Teaching(Box) && !bClosing)
    {
        const TCHAR* Hint;
        if (!bReadExit || !bOpenedCatalog || bBrowsedModules)
        {
            Hint=!bReadExit ? TEXT("按 Esc 返回，点击金色电梯查看终点")
                : !bOpenedCatalog ? TEXT("已查看终点。按 Esc 返回，试试右上角的图鉴入口")
                : TEXT("已学会浏览图鉴。按 Esc 返回关卡");
            Highlight(EAction::CloseArchive);
        }
        else if (GroupIndex==0)
        {
            Hint=TEXT("2 / 4    点击上方的组件分类，看看能装什么");
            Highlight(EAction::Group,1);
        }
        else
        {
            Hint=TEXT("2 / 4    点击「下一项」或滚动滚轮，查看另一件组件");
            Highlight(EAction::Page,1);
        }
        Label(Hint,TX,Height-45,1,Light,true);
    }
}

