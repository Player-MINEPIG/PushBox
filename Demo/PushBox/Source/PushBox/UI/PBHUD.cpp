#include "UI/PBHUD.h"
#include "Boards/PBBoards.h"
#include "Player/PBBox.h"
#include "Engine/Canvas.h"
#include "UI/PBScreen.h"
#include "UI/PBPlate.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "UI/Archive/PBArchivePreview.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Game/PBAudio.h"
#include "Game/PBGameMode.h"

namespace
{
    constexpr int32 FloorsPerPage=5;
    const FLinearColor Glass(.003,.009,.019,.95), Edge(.067,.19,.25), Cyan(.22,.90,.91), Muted(.52,.67,.71);
}

APBHUD::APBHUD()
{
    static ConstructorHelpers::FObjectFinder<UTexture2D> Top(TEXT("/Game/PushBox/Interface/T_ScrollTop"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Bottom(TEXT("/Game/PushBox/Interface/T_ScrollBottom"));
    RailTop=Top.Object;
    RailBottom=Bottom.Object;
}

void APBHUD::Rect(float X,float Y,float W,float H,FLinearColor Color)
{
    ActivePage->Image({X,Y},{W,H},Color);
}
void APBHUD::Line(FVector2D A,FVector2D B,FLinearColor Color,float Thickness)
{
    const FVector2D D=B-A, Size(D.Size(),Thickness);
    ActivePage->Image((A+B-Size)*.5,Size,Color,nullptr,FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)));
}
void APBHUD::Button(float X,float Y,float W,float H,const FString& Text,EAction Action,int32 Value,bool Active)
{
    Panel(X,Y,W,H,Active ? Cyan : Edge);
    Label(Text,X+W*.5f,Y+H*.5f,.9,Active ? Cyan : FLinearColor::White,true);
    Hit(X,Y,W,H,Action,Value,true);
}
void APBHUD::Sprite(UTexture* Texture,float X,float Y,float Size)
{
    if (Texture) ActivePage->Image({X,Y},{Size,Size},FLinearColor::White,Texture);
}

void APBHUD::Arrow(FVector2D Start,FVector2D End,FLinearColor Color)
{
    const FVector2D Along=(End-Start).GetSafeNormal();
    const FVector2D Side(-Along.Y,Along.X);
    Line(Start,End,Color,2);
    Line(End,End-Along*7+Side*4,Color,2);
    Line(End,End-Along*7-Side*4,Color,2);
}

void APBHUD::Compass(const APBBox& Box,float X,float Y)
{
    const FRotator View(-40.,Box.CameraYaw(),0.);
    const FVector Right=View.RotateVector(FVector::RightVector);
    const FVector Up=View.RotateVector(FVector::UpVector);
    const FVector2D Center(X,Y);

    for (int32 I=0;I<4;++I)
    {
        const FVector Axis=APBBox::Normal(I);
        const FVector2D Dir=FVector2D(Axis.Dot(Right),-Axis.Dot(Up)).GetSafeNormal();
        const FLinearColor Tint=Axis.Y<-.5 ? Cyan : FLinearColor(.76,.86,.91);
        Arrow(Center+Dir*6,Center+Dir*29,Tint);
        const FVector2D Pos=Center+Dir*43;
        Label(APBBox::DirectionName(I),Pos.X,Pos.Y,.94,Tint,true);
    }
    Rect(X-2,Y-2,4,4,Cyan);
}

void APBHUD::HiddenModules(const APBBox& Box)
{
    FVector Eye;
    FRotator View;
    GetOwningPlayerController()->GetPlayerViewPoint(Eye,View);
    auto Screen=[this](FVector P)
    {
        const FVector Pixel=Project(P);
        return FVector2D(Pixel.X,Pixel.Y)/Scale;
    };
    const FVector Origin=Box.GetActorLocation();
    const FVector2D Center=Screen(Origin);
    FVector2D Corners[8];
    for (int32 Corner=0;Corner<8;++Corner)
    {
        FVector Point=Origin;
        for (int32 Axis=0;Axis<3;++Axis)
            Point+=Box.FaceNormal(2*Axis)*((Corner&(1<<Axis)) ? 45. : -45.);
        Corners[Corner]=Screen(Point);
    }
    for (int32 Face=0;Face<6;++Face)
    {
        const int32 Item=Box.Inventory()->OnFace(Face);
        if (Item==INDEX_NONE) continue;
        const FVector Normal=Box.FaceNormal(Face);
        const FVector Mount=Origin+45.*Normal;
        if (Normal.Dot(Eye-Mount)>0.) continue;

        // Extend past the projected silhouette so the badge stays clear of the box.
        const FVector2D Anchor=Screen(Mount);
        FVector2D Dir=(Anchor-Center).GetSafeNormal();
        if (Dir.IsNearlyZero()) Dir=FVector2D(0,1);
        double EdgeDistance=0.;
        for (const FVector2D& Corner:Corners)
            EdgeDistance=FMath::Max(EdgeDistance,FVector2D::DotProduct(Corner-Anchor,Dir));
        const UPBModule* Spec=Box.Inventory()->Items()[Item].Spec();
        const FLinearColor Tint=Spec->Style().Color;
        const double Length=EdgeDistance+20.;
        for (double D=0.;D<Length;D+=8.)
        {
            const FVector2D A=Anchor+Dir*D;
            const FVector2D B=Anchor+Dir*FMath::Min(D+4.5,Length);
            Line(A,B,Glass,3.5);
            Line(A,B,Tint,1.8);
        }
        const FVector2D Badge=Anchor+Dir*(Length+16.);
        Panel(Badge.X-17,Badge.Y-16,34,32,Tint);
        Sprite(Spec->Sprite,Badge.X-13,Badge.Y-13,26);
        Hit(Badge.X-17,Badge.Y-16,34,32,EAction::Fire,Item,true);
    }
}

void APBHUD::Dock(const APBBox& Box,int32 Side)
{
    const int32 Face=Box.FaceForScreen(static_cast<EPBScreenSide>(Side));
    const int32 Item=Box.Inventory()->OnFace(Face);
    const auto* Spec=Item>=0 ? Box.Inventory()->Items()[Item].Spec() : nullptr;
    const auto Tint=Spec ? Spec->Style().Color : Edge;
    static const FName Slots[]={TEXT("Slot_DockW"),TEXT("Slot_DockA"),TEXT("Slot_DockS"),TEXT("Slot_DockD")};
    FVector2D P,S;
    if (!ActivePage->Region(Slots[Side],P,S)) return;
    auto* Frame=Cast<UPBPlate>(ActivePage->GetWidgetFromName(Slots[Side]));
    if (Frame) Frame->Style(Tint,Frame->Face,false);
    const float X=P.X+(S.X-146)*.5,Y=P.Y+(S.Y-54)*.5;
    if (Spec) Sprite(Spec->Sprite,X+17,Y+6,42);
    else { Line({X+27,Y+27},{X+47,Y+27},Muted,1.5); }
    Line({X+68,Y+9},{X+61,Y+45},Edge);
    static const TCHAR* Keys[]={TEXT("W"),TEXT("A"),TEXT("S"),TEXT("D")};
    const bool ShowRoll=Spec && Spec->IsA<UPBRoller>() && Box.FaceNormal(Face).Z<-.99;
    Label(Keys[Side],X+(ShowRoll ? 88 : 103),Y+27,1.15,Spec ? Tint : Muted,true);
    if (ShowRoll)
    {
        const FVector Direction=Box.RollerDirection(Face,Box.Inventory()->Items()[Item].MountTurns);
        const FVector Local=FRotator(-40.,Box.CameraYaw(),0.).UnrotateVector(Direction);
        const FVector2D Axis=FVector2D(Local.Y,-Local.Z).GetSafeNormal();
        const FVector2D Center(X+115,Y+27);
        Arrow(Center-Axis*10,Center+Axis*10,Tint);
    }
    if (Spec && Box.CooldownLeft(Item)>0 && Spec->Cooldown>0)
        Rect(X+9,Y+50,123*(1.-Box.CooldownLeft(Item)/Spec->Cooldown),2,Tint);
    HitPlate(Frame,P,S,EAction::Direction,Side);
}

bool APBHUD::IsIntro(const APBBox& Box)
{
    const auto& Room=*Box.Floor();
    return !Room.bIndependent && !Room.bHard && Room.FloorId==TEXT("01_Ignition");
}

int32 APBHUD::WestFace(const APBBox& Box)
{
    for (int32 Face=0;Face<6;++Face)
        if (Box.FaceNormal(Face).X<-.99) return Face;
    return INDEX_NONE;
}

void APBHUD::Highlight(EAction Action,int32 Value)
{
    // Follow the actual hit region, including Designer offsets and viewport scaling.
    for (const FButton& B:Buttons)
    {
        if (B.Action!=Action || B.Value!=Value) continue;
        const FVector2D Min=B.Bounds.Min/Scale-FVector2D(5,5);
        const FVector2D Max=B.Bounds.Max/Scale+FVector2D(5,5);
        const FLinearColor Gold(1,.72,.18);
        for (int32 I=0;I<4;++I)
        {
            const FVector2D P(I&1 ? Max.X : Min.X,I&2 ? Max.Y : Min.Y);
            Line(P,P+FVector2D(I&1 ? -14 : 14,0),Gold,3);
            Line(P,P+FVector2D(0,I&2 ? -10 : 10),Gold,3);
        }
        return;
    }
}

void APBHUD::IntroFlight(const APBBox& Box)
{
    const bool AtStart=Box.TileHere()==Box.Floor()->StartTile;
    const int32 West=WestFace(Box);
    const int32 Motor=West==INDEX_NONE ? INDEX_NONE : Box.Inventory()->OnFace(West);
    FString Stage,Hint,Action;
    if (!bReadExit && AtStart)
    {
        Stage=TEXT("1 / 4    认识终点");
        Hint=TEXT("金色电梯是本层终点");
        Action=TEXT("点击电梯，查看地块说明");
        const FVector Pixel=Project(Box.Floor()->ExitTile->GetActorLocation());
        const FVector2D P=FVector2D(Pixel.X,Pixel.Y)/Scale;
        const float Bob=4*FMath::Sin(FPlatformTime::Seconds()*4.);
        const FVector2D Tip=P+FVector2D(0,-31+Bob);
        for (const FVector2D Offset:{FVector2D(0,-52),FVector2D(-13,-15),FVector2D(13,-15)})
        {
            Line(Tip+Offset,Tip,Glass,8);
            Line(Tip+Offset,Tip,FLinearColor(1,.72,.18),4);
        }
    }
    else if ((!bOpenedCatalog || !bBrowsedModules) && AtStart)
    {
        Stage=TEXT("2 / 4    浏览图鉴");
        Hint=TEXT("右上角显示脚下的地块");
        Action=TEXT("点击右上角「地块图鉴」");
        Highlight(EAction::Archive);
    }
    else if (Motor==INDEX_NONE)
    {
        Stage=TEXT("3 / 4    装配推进器");
        Hint=TEXT("在起点给方块装上动力");
        Action=AtStart ? TEXT("点击「改装组件」") : TEXT("按 R 回到起点改装");
        Highlight(EAction::Refit);
    }
    else
    {
        Stage=TEXT("4 / 4    抵达终点");
        Hint=AtStart ? TEXT("向西喷气，向东前进一格") : TEXT("还差一格就到金色电梯了");
        const bool Left=Box.FaceForScreen(EPBScreenSide::Left)==West;
        const bool Right=Box.FaceForScreen(EPBScreenSide::Right)==West;
        if (!Box.Settled() || Box.CooldownLeft(Motor)>0) Action=TEXT("等待方块停稳、推进器冷却");
        else if (Left || Right)
        {
            Action=Left ? TEXT("按 A 或点击 A 栏推进") : TEXT("按 D 或点击 D 栏推进");
            Highlight(EAction::Direction,int32(Left ? EPBScreenSide::Left : EPBScreenSide::Right));
        }
        else
        {
            Action=TEXT("按数字 1 启动推进器");
            Highlight(EAction::Fire,Motor);
        }
    }
    const float X=Width-149;
    Panel(X-131,88,262,146,Edge);
    Label(Stage,X,112,.95,Cyan,true);
    Label(Hint,X,143,.9,Muted,true);
    Label(Action,X,169,1,FLinearColor::White,true);
    Button(X-54,193,108,28,TEXT("跳过教学"),EAction::ToggleIntro);
}

void APBHUD::Flight(const APBBox& Box)
{
    const auto& Room=*Box.Floor();
    HiddenModules(Box);
    if (Room.bIndependent)
        Button(296,16,170,37,Boards()->FromEditor ? TEXT("返回编辑器") : TEXT("返回独立关卡"),EAction::LeaveBoard);
    Control(TEXT("Slot_Menu"),EAction::Menu);
    FVector2D P,S;
    ActivePage->Place(TEXT("Slot_Level"),P,S);
    FString Caption=(Room.bHard ? TEXT("困难 · ") : TEXT(""))+Room.Title.ToString();
    if (Caption.Len()>12) Caption=Caption.Left(11)+TEXT("…");
    if (auto* Title=Cast<UTextBlock>(ActivePage->GetWidgetFromName(TEXT("Text_Level"))))
        if (Title->GetText().ToString()!=Caption) Title->SetText(FText::FromString(Caption));
    if (ActivePage->Region(TEXT("Slot_Compass"),P,S))
        Compass(Box,P.X+S.X*.5,P.Y+S.Y*.5);
    if (Room.bLayered)
    {
        Label(FString::Printf(TEXT("高度  %.1f 层"),(Box.GetActorLocation().Z-45.)/100.),149,232,1.,Cyan,true);
        Label(TEXT("空格启动底喷  ·  数字键启动组件"),149,254,.78,Muted,true);
    }
    FString Circuit = Room.CircuitStatus();
    if (Room.bSealGyro && Box.Inventory()->Items().ContainsByPredicate(
        [](const FPBItem& Item){ return Item.Spec()->IsA<UPBGyro>(); }))
        Circuit+=TEXT("   回转盘封印");
    if (!Circuit.IsEmpty()) Label(Circuit,149,202,.88,Cyan,true);
    if (Box.CanRefit()) Control(TEXT("Slot_Refit"),EAction::Refit);
    const auto* Tile=Box.TileHere();
    const double Now=FPlatformTime::Seconds();
    if (TerrainEnteredAt<0 || Tile!=ShownTile.Get())
    {
        ShownTile=Tile;
        TerrainEnteredAt=Now+(Box.Phase()==EPBPhase::RideIn ? .25 : 0.);
    }
    const float Extend=FMath::SmoothStep(0.,.42,Now-TerrainEnteredAt);
    const float RX=Width-192*Extend;
    const double Rate=Boards()->PlayRate;
    Button(Width-303,24,98,38,Rate==.5 ? TEXT("0.5×") : Rate==2. ? TEXT("2×") : TEXT("1×"),EAction::Rate);
    Panel(RX,16,212,54,Cyan);
    Label(TEXT("地块图鉴"),RX+101,31,.8,Muted,true);
    Label(Tile ? FPBTileEntry::From(*Tile).Name() : TEXT("悬空"),RX+101,53,1.05,FLinearColor::White,true);
    Line({RX+26,38},{RX+21,43},Cyan,2);
    Line({RX+21,43},{RX+26,48},Cyan,2);
    Cassette=FBox2D(FVector2D(RX,16)*Scale,FVector2D(RX+212,70)*Scale);
    Hit(RX,16,212,54,EAction::Archive,0,true);
    for (int32 Side=0;Side<4;++Side) Dock(Box,Side);
    Control(TEXT("Slot_Right"),EAction::Turn,1);
    Control(TEXT("Slot_Left"),EAction::Turn,-1);
    if (Overlay==EOverlay::None && Teaching(Box) && Box.Phase()==EPBPhase::Free)
        IntroFlight(Box);
    if (Box.Phase()==EPBPhase::RideOut) { Buttons.Reset(); return; }
    if (Box.Phase()!=EPBPhase::Complete && !Box.Feedback().IsEmpty())
        Label(Box.Feedback(),Width*.5,Height-134,1.,FLinearColor(1,.77,.43),true);
    if (Box.Phase()==EPBPhase::Complete)
    {
        Buttons.Reset();
        Rect(0,0,Width,Height,Glass);
        if (Room.bIndependent)
        {
            Label(TEXT("独立关卡已通关"),Width*.5,Height*.42,2,Cyan,true);
            Button(Width*.5-100,Height*.52,200,44,Boards()->FromEditor ? TEXT("返回编辑器") : TEXT("返回独立关卡"),EAction::LeaveBoard);
            return;
        }
        const float X=Width*.5f,Y=Height*.5f;
        Panel(X-262,Y-164,524,328,Cyan);
        Label(TEXT("本层已通关"),X,Y-113,1.8,Cyan,true);
        Label(Caption,X,Y-65,1.,FLinearColor::White,true);
        Label(Box.Feedback(),X,Y-31,.85,Muted,true);
        Button(X-230,Y+2,222,52,TEXT("返回标题"),EAction::Title);
        Button(X+8,Y+2,222,52,TEXT("打开关卡选择"),EAction::Floors);
        Button(X-230,Y+70,222,52,Room.bHard ? TEXT("前往最后的普通关") : TEXT("前往困难关"),EAction::Depart,0);
        if (Room.HasNextFloor())
            Button(X+8,Y+70,222,52,TEXT("前往下一关"),EAction::Depart,1,true);
        else
        {
            const FLinearColor Gray(.39,.41,.44);
            Panel(X+8,Y+70,222,52,Gray);
            Label(Room.Campaign->Floors.IsValidIndex(Box.Destination(true)) ?
                TEXT("下一关未解锁") : TEXT("已是最后一关"),X+119,Y+96,.9,Gray,true);
        }
    }
}

void APBHUD::Menu(const APBBox& Box)
{
    Rect(0,0,Width,Height,FLinearColor(0,0,0,.60));
    const float X=Width/2-205,Y=Height/2-139;
    Panel(X,Y,410,360,Edge);
    Label(Box.Floor()->Title.ToString(),X+205,Y+32,1.3,Cyan,true);
    if (IsIntro(Box))
        Button(X+125,Y-44,160,34,bSkipIntro ? TEXT("继续教学") : TEXT("跳过教学"),EAction::ToggleIntro);
    Control(TEXT("Slot_Guide"),EAction::Guide);
    Control(TEXT("Slot_Resume"),EAction::Resume);
    Control(TEXT("Slot_Archive"),EAction::Archive);
    if (Box.CanRefit()) Control(TEXT("Slot_Refit"),EAction::Refit);
    Control(TEXT("Slot_Restart"),EAction::Restart);
    if (!Box.Floor()->bIndependent) Control(TEXT("Slot_Floors"),EAction::Floors);
    if (Box.Floor()->bIndependent)
        Button(X+22,Y+261,366,34,Boards()->FromEditor ? TEXT("返回编辑器") : TEXT("返回独立关卡"),EAction::LeaveBoard);
    else Button(X+22,Y+261,366,34,Box.Floor()->bHard ? TEXT("查看普通关卡") : TEXT("查看困难关卡"),EAction::Difficulty);
    Control(TEXT("Slot_Title"),EAction::Title);
    Control(TEXT("Slot_Quit"),EAction::Quit);
}

void APBHUD::Guide(const APBBox& Box)
{
    const auto& Room=*Box.Floor();
    FString Hint=Room.Hint.ToString();
    if (IsIntro(Box))
        Hint=TEXT("点击「改装组件」，选西面。\n滚轮选中推进器，按回车，再点「完成改装」。\n向西喷气会向东移动一格。按数字 1 启动，\n等冷却结束再按一次，进入金色电梯。\n点击地块查看说明，右上角图鉴可切换分类。\n滚轮翻页，按 Esc 返回。");
    TArray<FString> Lines;
    Hint.ParseIntoArrayLines(Lines,true);
    TArray<FString> Rows;
    for (const FString& LineText:Lines)
        for (int32 Offset=0;Offset<LineText.Len();Offset+=24)
            Rows.Add(LineText.Mid(Offset,24));
    const float H=144+Rows.Num()*28;
    const float X=Width/2-250,Y=(Height-H)/2;
    Rect(0,0,Width,Height,FLinearColor(0,0,0,.6));
    Panel(X,Y,500,H,Edge);
    FVector2D P,S;
    if (ActivePage->Place(TEXT("Slot_Heading"),P,S))
    {
        // Follow the top of the variable-height guide while retaining the Designer offset.
        ActivePage->GetWidgetFromName(TEXT("Slot_Heading"))->SetRenderTranslation({0,108-H*.5});
        if (auto* Heading=Cast<UTextBlock>(ActivePage->GetWidgetFromName(TEXT("Text_Heading"))))
        {
            const FString Caption=TEXT("本层攻略 · ")+Room.Title.ToString();
            if (Heading->GetText().ToString()!=Caption) Heading->SetText(FText::FromString(Caption));
        }
    }
    for (int32 I=0;I<Rows.Num();++I)
        Label(Rows[I],X+250,Y+77+28*I,1,FLinearColor::White,true);
    Button(X+56,Y+H-54,182,34,TEXT("返回菜单"),EAction::Menu);
    Button(X+262,Y+H-54,182,34,TEXT("继续游戏"),EAction::Resume);
}

void APBHUD::OpenDirectory(const APBBox& Box,bool Opposite)
{
    const auto* Room=Box.Floor();
    DirectoryCampaign=Room ? Room->Campaign.Get() :
        GetWorld()->GetAuthGameMode<APBGameMode>()->ActiveCampaign.LoadSynchronous();
    if (!DirectoryCampaign || DirectoryCampaign->Floors.IsEmpty()) return;
    const auto* Progress=GetGameInstance()->GetSubsystem<UPBInventory>();
    bBrowseHard=(Room && Room->bHard)!=Opposite;
    const auto& Floors=DirectoryCampaign->Floors;
    const FName Last=Room ? Room->FloorId : Progress->RememberedFloor(false);
    int32 Index=Floors.IndexOfByPredicate([Last](const FPBChapter& F){ return F.FloorId==Last; });
    if (!Room && !Progress->CanPlay(*DirectoryCampaign,Index,false))
    {
        Index=0;
        while (Progress->CanPlay(*DirectoryCampaign,Index+1,false)) ++Index;
    }
    FloorSection=FMath::Max(0,Index)/FloorsPerPage;
    DirectoryReturn=Overlay;
    Overlay=EOverlay::Floors;
}

void APBHUD::FloorDirectory()
{
    const auto& Floors=DirectoryCampaign->Floors;
    const auto* Progress=GetGameInstance()->GetSubsystem<UPBInventory>();
    const int32 First=FloorSection*FloorsPerPage;
    const int32 Pages=FMath::DivideAndRoundUp(Floors.Num(),FloorsPerPage);
    const float X=Width*.5f-408,Y=Height*.5f-248;
    Rect(0,0,Width,Height,FLinearColor(.003,.009,.024,.91));
    Control(TEXT("Slot_Back"),EAction::Back);
    Control(TEXT("Slot_Library"),EAction::Library);
    Button(Width-530,22,154,40,Progress->AllOpen() ? TEXT("恢复逐关解锁") : TEXT("全解锁"),EAction::UnlockAll,0,Progress->AllOpen());
    Button(Width-362,22,186,40,bBrowseHard ? TEXT("切换到普通模式") : TEXT("切换到困难模式"),EAction::Difficulty,0,true);
    int32 Wins=0;
    for (const auto& Floor:Floors) if (Progress->Cleared(Floor.FloorId,bBrowseHard)) ++Wins;
    Label(bBrowseHard ? TEXT("困难模式") : TEXT("普通模式"),X+408,Y+23,1.7,Cyan,true);
    Label(FString::Printf(TEXT("%s    ·    已通关 %d / %d"),*Floors[First].Section,Wins,Floors.Num()),X+408,Y+68,1.,FLinearColor::White,true);
    for (int32 I=First;I<FMath::Min(First+FloorsPerPage,Floors.Num());++I)
    {
        const auto& Floor=Floors[I];
        const bool Play=Progress->CanPlay(*DirectoryCampaign,I,bBrowseHard);
        const bool Won=Progress->Cleared(Floor.FloorId,bBrowseHard);
        const int32 Slot=I-First;
        const float Left=X,Top=Y+101+62*Slot;
        const FLinearColor Tint=Play ? Cyan : Muted;
        Panel(Left,Top,816,52,Play ? Cyan : Edge,Play);
        Label(FString::Printf(TEXT("%02d"),I+1),Left+46,Top+26,1.26,Tint,true);
        Label(Floor.Caption,Left+108,Top+26,1.1,Play ? FLinearColor::White : Muted,false,true);
        Label(Floor.Lesson,Left+480,Top+26,.94,Play ? Cyan : Muted,true);
        const FString Status=Play ? (Won ? TEXT("已通关") : TEXT("进入")) :
            FString::Printf(TEXT("需通过普通 %02d"),bBrowseHard ? I+1 : I);
        Label(Status,Left+710,Top+26,.86,Tint,true);
        if (Play) Hit(Left,Top,816,52,EAction::Travel,I,true);
    }
    if (First>0) Button(X,Y+424,138,38,TEXT("上一章"),EAction::Section,-1);
    if (FloorSection+1<Pages) Button(X+678,Y+424,138,38,TEXT("下一章"),EAction::Section,1);
    Label(FString::Printf(TEXT("%d / %d"),FloorSection+1,Pages),X+408,Y+443,1,Cyan,true);
    Label(Progress->AllOpen() ? TEXT("全解锁已开启，通关记录单独保存") : TEXT("通过普通关可解锁下一关和本关的困难模式"),
        X+408,Y+493,.89,Muted,true);
}

void APBHUD::DrawHUD()
{
    Super::DrawHUD();
    Buttons.Reset();
    APBBox* Box=Cast<APBBox>(GetOwningPawn());
    if (!Canvas || !Box) return;
    Scale=FMath::Max(.1f,FMath::Min(Canvas->SizeX/1220.f,Canvas->SizeY/710.f));
    Width=Canvas->SizeX/Scale;
    Height=Canvas->SizeY/Scale;
    VisiblePages.Reset();
    ActivePage=nullptr;
    Layout(Box);
    for (auto& Pair:Screens)
        if (!VisiblePages.Contains(Pair.Key)) Pair.Value->SetVisibility(ESlateVisibility::Collapsed);
    if (ActivePage) ActivePage->FinishFrame();
}

void APBHUD::ShowScreen(FName Name,int32 Order)
{
    if (ActivePage) ActivePage->FinishFrame();
    auto& Page=Screens.FindOrAdd(Name);
    if (!Page)
    {
        const FString Asset=TEXT("WBP_")+Name.ToString();
        const FString Path=TEXT("/Game/PushBox/Interface/")+Asset+TEXT(".")+Asset+TEXT("_C");
        Page=CreateWidget<UPBScreen>(GetOwningPlayerController(),LoadClass<UPBScreen>(nullptr,*Path));
        checkf(Page,TEXT("Missing UI asset %s"),*Path);
        Page->AddToViewport(Order);
        Page->SetRenderTransformPivot(FVector2D::ZeroVector);
    }
    VisiblePages.Add(Name);
    ActivePage=Page;
    ActivePage->bAngledPanels=Name!=TEXT("Menu") && Name!=TEXT("Guide") && Name!=TEXT("Title");
    const float Units=Scale/UWidgetLayoutLibrary::GetViewportScale(this);
    ActivePage->SetVisibility(ESlateVisibility::HitTestInvisible);
    ActivePage->BeginFrame({Width,Height},Units);
}

void APBHUD::HitPlate(const UPBPlate* Frame,FVector2D P,FVector2D S,EAction Action,int32 Value)
{
    Buttons.Add({FBox2D(P*Scale,(P+S)*Scale),Action,Value,
                 Frame ? Frame->Cut(S.Y)*Scale : 0.f});
}

void APBHUD::Control(FName Name,EAction Action,int32 Value)
{
    FVector2D P,S;
    if (!ActivePage->Place(Name,P,S)) return;
    auto* Frame=Cast<UPBPlate>(ActivePage->GetWidgetFromName(Name));
    HitPlate(Frame,P,S,Action,Value);
    auto* Caption=Frame ? Cast<UTextBlock>(Frame->GetContent()) : nullptr;
    if (Action==EAction::Group && Frame)
    {
        const bool Selected=Value==GroupIndex;
        Frame->Style(Selected ? Cyan : Edge,Frame->Face,false);
        if (Caption)
            Caption->SetColorAndOpacity(Selected ? Cyan : FLinearColor::White);
    }
    if (Action==EAction::Menu && Name==TEXT("Slot_Menu") && Caption && Caption->GetText().IsEmpty())
        for (int32 I=0;I<3;++I)
            Line(P+S*.5+FVector2D(-8,-5+5*I),P+S*.5+FVector2D(8,-5+5*I),Cyan,2);
}

void APBHUD::Layout(APBBox* Box)
{
    if (Box->IsTitle() && Boards()->ReturnTo!=EPBReturn::None)
    {
        const auto Return=Boards()->ReturnTo;
        Boards()->ReturnTo=EPBReturn::None;
        if (Return==EPBReturn::Editor) BoardCommand(1);
        else
        {
            OpenDirectory(*Box);
            LibraryReturn=EOverlay::Floors;
            Boards()->Refresh(CatalogCampaign(),Boards()->BrowseOfficial);
            Overlay=EOverlay::Library;
        }
    }
    if (Overlay==EOverlay::Editor || Overlay==EOverlay::Library) { ShowScreen(Overlay==EOverlay::Editor ? TEXT("Editor") : TEXT("Library")); BoardScreen(); return; }
    if (Overlay==EOverlay::Floors) { ShowScreen(TEXT("Floors")); FloorDirectory(); return; }
    if (Box->IsTitle())
    {
        ShowScreen(TEXT("Title"));
        FVector2D P,S;
        ActivePage->Place(TEXT("Slot_Heading"),P,S);
        Rect(P.X+3,P.Y+S.Y-2,64,2,Cyan);
        Control(TEXT("Slot_Start"),EAction::Start);
        Control(TEXT("Slot_Editor"),EAction::Editor);
        Control(TEXT("Slot_Quit"),EAction::Quit);
        return;
    }
    if (!Box->Floor() || !Box->Inventory()) return;
    if (IsRefitting())
    {
        ShowScreen(TEXT("Refit"));
        Refit(*Box);
        return;
    }
    ShowScreen(TEXT("Flight"));
    Flight(*Box);
    if (BlocksGameplay()) Buttons.Reset();
    if (Overlay==EOverlay::Menu) { ShowScreen(TEXT("Menu"),1); Menu(*Box); }
    if (Overlay==EOverlay::Guide) { ShowScreen(TEXT("Guide"),1); Guide(*Box); }
    if (Overlay==EOverlay::Archive) { ShowScreen(TEXT("Archive"),1); Archive(*Box); }
}

void APBHUD::Scroll(int32 Direction)
{
    if (Overlay==EOverlay::Editor) Boards()->Zoom=FMath::Clamp(Boards()->Zoom-Direction*4,12,72);
    if (IsRefitting() && !Station.bMap) CycleRefit(Direction);
    if (Overlay==EOverlay::Archive && !bClosing) Page(Direction);
}

void APBHUD::Back()
{
    if (IsRefitting())
    {
        if (Station.bMap) Station.bMap=false;
        else if (Station.bChoosing)
        {
            Station.bChoosing=false;
            if (auto* Box=Cast<APBBox>(GetOwningPawn())) Box->DressFaces();
        }
        else Station.bClosing=true;
        Buttons.Reset();
        return;
    }
    if (Overlay==EOverlay::Library || Overlay==EOverlay::Editor)
    {
        if (NameDialog) return;
        if (Pending || !PendingDeletePath.IsEmpty())
        {
            Pending=0;
            PendingDeletePath.Reset();
            Buttons.Reset();
            return;
        }
        Overlay=Overlay==EOverlay::Library ? LibraryReturn : EOverlay::None;
        Buttons.Reset();
        return;
    }
    if (Overlay==EOverlay::Archive) { bClosing=!bClosing; return; }
    if (Overlay==EOverlay::Floors) { Overlay=DirectoryReturn; Buttons.Reset(); return; }
    if (Overlay==EOverlay::Guide) { Overlay=EOverlay::Menu; Buttons.Reset(); return; }
    Overlay=Overlay==EOverlay::None ? EOverlay::Menu : EOverlay::None;
    Buttons.Reset();
}

bool APBHUD::PullArchive(FVector2D Pixel, APBBox&)
{
    if (BlocksGameplay() || !Buttons.ContainsByPredicate([Pixel](const FButton& B){
        return B.Action==EAction::Archive && B.Contains(Pixel);
    })) return false;
    OpenArchive();
    return true;
}

bool APBHUD::Click(FVector2D Pixel,APBBox& Box)
{
    if (IsRefitting() && Station.bMap) { Back(); return true; }
    for (const FButton B:Buttons)
    {
        if (!B.Contains(Pixel)) continue;
        if (B.Action!=EAction::Fire && B.Action!=EAction::Direction) UPBAudio::Cue(this,TEXT("Select"));
        switch (B.Action)
        {
        case EAction::ToggleIntro:
            bSkipIntro=!bSkipIntro;
            Overlay=EOverlay::None;
            Buttons.Reset();
            return true;
        case EAction::Map: Station.bMap=!Station.bMap; Buttons.Reset(); return true;
        case EAction::Back: Back(); break;
        case EAction::Board: BoardCommand(B.Value); break;
        case EAction::Editor: BoardCommand(1); break;
        case EAction::Library:
            LibraryReturn=Overlay;
            BoardCommand(2);
            break;
        case EAction::LeaveBoard: LeaveBoard(); break;
        case EAction::DeleteBoard:
        {
            const auto& Files=Boards()->Files;
            if (Overlay==EOverlay::Library && Files.IsValidIndex(B.Value) && !Files[B.Value].Official)
                PendingDeletePath=Files[B.Value].Path;
            Buttons.Reset();
            return true;
        }
        case EAction::Start: OpenDirectory(Box); break;
        case EAction::Title:
            UGameplayStatics::OpenLevel(this,TEXT("/Game/PushBox/Maps/Title")); break;
        case EAction::Quit:
            UKismetSystemLibrary::QuitGame(this,GetOwningPlayerController(),EQuitPreference::Quit,false); break;
        case EAction::Floors: OpenDirectory(Box); break;
        case EAction::Section: FloorSection+=B.Value; break;
        case EAction::Align: TurnMount(Box,B.Value); break;
        case EAction::UnlockAll: GetGameInstance()->GetSubsystem<UPBInventory>()->ToggleAll(); break;
        case EAction::Difficulty:
            if (Overlay==EOverlay::Floors) bBrowseHard=!bBrowseHard;
            else OpenDirectory(Box,true);
            break;
        case EAction::Depart:
            Box.Depart(Box.Destination(B.Value!=0),B.Value ? Box.Floor()->bHard : !Box.Floor()->bHard,B.Value!=0);
            break;
        case EAction::Travel:
        {
            auto* Inventory=GetGameInstance()->GetSubsystem<UPBInventory>();
            if (!DirectoryCampaign || !Inventory->CanPlay(*DirectoryCampaign,B.Value,bBrowseHard)) break;
            if (Box.Phase()==EPBPhase::Complete && !Box.Floor()->bIndependent)
            {
                if (Box.Depart(B.Value,bBrowseHard,false)) Overlay=EOverlay::None;
                break;
            }
            Inventory->PrepareSelection();
            UPBBoards::Travel(this,DirectoryCampaign,B.Value,bBrowseHard);
            break;
        }
        case EAction::Menu: Overlay=EOverlay::Menu; break;
        case EAction::Guide: Overlay=EOverlay::Guide; break;
        case EAction::Resume: Overlay=EOverlay::None; break;
        case EAction::Refit: OpenRefit(); break;
        case EAction::Rate: Boards()->CycleRate(); break;
        case EAction::Archive: OpenArchive(); break;
        case EAction::CloseArchive: bClosing=true; break;
        case EAction::Restart: Box.Restart(); Overlay=EOverlay::None; break;
        case EAction::Turn: Box.TurnCamera(B.Value); break;
        case EAction::Direction: Box.FireDirection(static_cast<EPBScreenSide>(B.Value)); break;
        case EAction::Fire: Box.Fire(B.Value); break;
        case EAction::PickFace: ChooseRefitFace(B.Value); break;
        case EAction::PickItem: SelectRefitSlot(B.Value); break;
        case EAction::CycleItem: CycleRefit(B.Value); break;
        case EAction::ExitRefit: Back(); break;
        case EAction::Group: ArchiveGroup(B.Value); break;
        case EAction::Page: Page(B.Value); break;
        }
        if (Overlay==EOverlay::Floors) Buttons.Reset();
        return true;
    }
    if (IsRefitting())
    {
        if (Station.bChoosing && !Station.Picker.IsInsideOrOn(Pixel)) AcceptRefit();
        else if (!Station.bChoosing && Station.Focus<=0 && Station.Flight>=1) Back();
        return true;
    }
    if (Box.IsTitle() || BlocksGameplay() || Box.Phase()==EPBPhase::Complete) return true;
    FVector Origin,Ray;
    auto* PC=GetOwningPlayerController();
    if (!PC || !PC->DeprojectScreenPositionToWorld(Pixel.X,Pixel.Y,Origin,Ray)) return false;
    double Distance=100000.;
    const int32 Face=Box.FaceHit(Origin,Ray,&Distance);
    if (const auto* Tile=Box.Floor()->PickTile(Origin,Ray,Distance))
    {
        if (Teaching(Box) && Tile==Box.Floor()->ExitTile) bReadExit=true;
        OpenTileArchive(Tile);
    }
    else if (Face!=INDEX_NONE) OpenRefit();
    else return false;
    return true;
}

