#include "UI/PBHUD.h"
#include "UI/PBScreen.h"
#include "HAL/FileManager.h"
#include "Boards/PBBoards.h"
#include "Game/PBGameMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Framework/Application/SlateApplication.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableTextBox.h"

namespace
{
    enum Command
    {
        OpenEditor=1,LocalFiles,Templates,NewBoard,Save,Play,Undo,Redo,EditTitle,Hint,Seal,
        Prev,Next,PrevBrush,NextBrush,PrevPart,NextPart,Erase,Socket,Roll,Confirm,Cancel,LayerUp,LayerDown,View,
        BrushBase=1000,PlusBase=10000,MinusBase=20000,EditBase=30000,PlayBase=40000
    };
    constexpr int32 BrushesPerPage=9;
    constexpr int32 Rubber=-2,SocketTool=-3,RollTool=-4;
    const FLinearColor Aqua(.14,.86,.86),Grey(.55,.7,.79),Gold(1,.68,.19);
    const FString Deck=TEXT("/Game/PushBox/Surfaces/Deck.Deck");
    FString Lift(bool Start)
    {
        return Start ? TEXT("/Game/PushBox/Surfaces/LiftStart.LiftStart") : TEXT("/Game/PushBox/Surfaces/LiftExit.LiftExit");
    }
    FPBBoard Starter()
    {
        FPBBoard B;
        B.Title=TEXT("新关卡");
        B.Tiles.Add({0,0,0},FPBCell{Lift(true),true});
        B.Tiles.Add({1,0,0},FPBCell{Deck});
        B.Tiles.Add({2,0,0},FPBCell{Lift(false),false,true});
        B.Modules.Add(FPBPart{UPBThruster::StaticClass()->GetPathName()});
        return B;
    }
    // Screen axes in cell units. Picking inverts the same basis used for drawing.
    struct FBoardProjection
    {
        FVector2D Row{0,-1},Col{1,0};
        double Rise=0;
        FBoardProjection(bool Side,double Yaw,double Pitch)
        {
            if (!Side) return;
            const double Y=FMath::DegreesToRadians(Yaw),P=FMath::DegreesToRadians(Pitch);
            Row={FMath::Sin(Y),-FMath::Cos(Y)*FMath::Sin(P)};
            Col={FMath::Cos(Y),FMath::Sin(Y)*FMath::Sin(P)};
            Rise=1.38*FMath::Cos(P);
        }
        FIntPoint Pick(FVector2D D) const
        {
            const double Det=Row.X*Col.Y-Row.Y*Col.X;
            return {FMath::RoundToInt32((D.X*Col.Y-D.Y*Col.X)/Det),
                    FMath::RoundToInt32((Row.X*D.Y-Row.Y*D.X)/Det)};
        }
    };

    FVector2D Origin(float W,float H) { return {W*.5,(H+30)*.5}; }
}

UPBBoards* APBHUD::Boards() const { return GetGameInstance()->GetSubsystem<UPBBoards>(); }
UPBCampaign* APBHUD::CatalogCampaign() const
{
    return GetWorld()->GetAuthGameMode<APBGameMode>()->ActiveCampaign.LoadSynchronous();
}

void APBHUD::LeaveBoard()
{
    Boards()->ReturnTo=Boards()->FromEditor ? EPBReturn::Editor : EPBReturn::Library;
    UGameplayStatics::OpenLevel(this,TEXT("/Game/PushBox/Maps/Title"));
}

void APBHUD::RenameBoard(bool EditHint)
{
    if (NameDialog) return;
    auto* Class=LoadClass<UUserWidget>(nullptr,TEXT("/Game/PushBox/Interface/WBP_TextEntry.WBP_TextEntry_C"));
    auto* Dialog=CreateWidget<UUserWidget>(GetOwningPlayerController(),Class);
    auto* Field=Dialog ? Cast<UEditableTextBox>(Dialog->GetWidgetFromName(TEXT("Entry"))) : nullptr;
    if (!ensure(Field)) return;
    NameDialog=Dialog;
    bEditingHint=EditHint;
    const auto& Draft=Boards()->Draft;
    Field->SetText(FText::FromString(EditHint ? Draft.Hint : Draft.Title));
    Field->OnTextCommitted.AddDynamic(this,&APBHUD::CommitBoardText);
    Dialog->AddToViewport(50);
    Dialog->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Field->SetKeyboardFocus();
}

void APBHUD::CommitBoardText(const FText& Text,ETextCommit::Type Method)
{
    if (!NameDialog) return;
    if (Method==ETextCommit::OnEnter)
    {
        auto* S=Boards();
        S->Snapshot();
        (bEditingHint ? S->Draft.Hint : S->Draft.Title)=Text.ToString().TrimStartAndEnd().Left(bEditingHint ? 512 : 32);
    }
    auto* Dialog=NameDialog.Get();
    NameDialog=nullptr;
    Dialog->RemoveFromParent();
    FSlateApplication::Get().SetAllUserFocusToGameViewport();
}

void APBHUD::BoardCommand(int32 Id)
{
    auto& S=*Boards();
    if (Id==LayerUp || Id==LayerDown || Id==View)
    {
        Painting=false;
        if (Id==View) S.SideView=!S.SideView;
        else S.Layer=FMath::Clamp(S.Layer+(Id==LayerUp ? 1 : -1),0,16);
        return;
    }
    auto* Campaign=CatalogCampaign();
    if (!Campaign || Campaign->Floors.IsEmpty()) return;
    S.Catalog(Campaign);
    if (!PendingDeletePath.IsEmpty())
    {
        const FString Path=PendingDeletePath;
        PendingDeletePath.Reset();
        Buttons.Reset();
        if (Id!=Confirm) return;
        const bool Local=S.Files.ContainsByPredicate([&](const FPBBoardFile& F){
            return !F.Official && F.Path==Path;
        });
        if (!Local || !IFileManager::Get().Delete(*Path,true))
        {
            S.Notice=TEXT("删除失败，请检查文件是否存在或只读");
            S.Refresh(Campaign,false);
            return;
        }
        if (S.File==Path)
        {
            S.File.Reset();
            S.Dirty=true;
            S.Notice=TEXT("已删除本机文件。编辑器保留了未保存的草稿");
        }
        else S.Notice=TEXT("已删除本机关卡");
        S.Refresh(Campaign,false);
        return;
    }
    const bool Confirmed=Id==Confirm;
    if (Confirmed) Id=Pending;
    Pending=0;
    S.Notice.Reset();
    if (Id==Cancel) return;
    if (!Confirmed && S.Dirty && (Id==NewBoard || (Id>=EditBase && Id<PlayBase)))
    {
        Pending=Id;
        return;
    }
    auto& B=S.Draft;
    if (Id==OpenEditor || Id==NewBoard)
    {
        if (!S.HasDraft || Id==NewBoard) S.Edit(Starter(),{});
        Brush=S.Brushes.IndexOfByKey(Deck);
        Overlay=EOverlay::Editor;
    }
    else if (Id==LocalFiles || Id==Templates)
    {
        S.Page=0;
        S.Refresh(Campaign,Id==Templates);
        Overlay=EOverlay::Library;
    }
    else if (Id==Prev || Id==Next) S.Page+=Id==Next ? 1 : -1;
    else if (Id==PrevBrush || Id==NextBrush) PalettePage+=Id==NextBrush ? 1 : -1;
    else if (Id==PrevPart || Id==NextPart) PartPage+=Id==NextPart ? 1 : -1;
    else if (Id==EditTitle || Id==Hint) RenameBoard(Id==Hint);
    else if (Id==Undo || Id==Redo) S.Undo(Id==Redo);
    else if (Id==Seal) { S.Snapshot(); B.Seal=false; }
    else if (Id==Erase || Id==Socket || Id==Roll) Brush=Id==Erase ? Rubber : Id==Socket ? SocketTool : RollTool;
    else if (Id==Save)
    {
        if (B.Title.TrimStartAndEnd().IsEmpty()) { S.Notice=TEXT("请填写关卡名称"); return; }
        const FString Path=S.File.IsEmpty() ? S.Folder()/(FGuid::NewGuid().ToString()+TEXT(".json")) : S.File;
        if (!B.Write(Path)) { S.Notice=TEXT("保存失败，请检查本机目录"); return; }
        S.File=Path;
        S.Dirty=false;
        const FString Issue=S.Validate(B);
        S.Notice=Issue.IsEmpty() ? TEXT("已保存到本机独立关卡") : TEXT("草稿已保存，试玩前")+Issue;
    }
    else if (Id>=EditBase || Id==Play)
    {
        FPBBoard Data;
        if (Id==Play) Data=B;
        else
        {
            const int32 I=Id-(Id>=PlayBase ? PlayBase : EditBase);
            if (!S.Files.IsValidIndex(I)) return;
            const auto& F=S.Files[I];
            if (!Data.Read(F.Path)) { S.Notice=TEXT("无法读取关卡，请检查文件格式和版本"); return; }
            if (Id<PlayBase)
            {
                S.Edit(MoveTemp(Data),F.Official ? FString() : F.Path);
                if (F.Official) { S.Dirty=true; S.Notice=TEXT("正在编辑副本，保存后可在本机找到"); }
                Brush=S.Brushes.IndexOfByKey(Deck);
                Overlay=EOverlay::Editor;
                return;
            }
        }
        S.Notice=S.Validate(Data);
        if (!S.Notice.IsEmpty()) return;
        S.Playing=MoveTemp(Data);
        S.FromEditor=Id==Play;
        UPBBoards::OpenGame(this,TEXT("PBLocal=1"));
    }
    else if (Id>=PlusBase)
    {
        const bool Add=Id<MinusBase;
        const int32 I=Id-(Add ? PlusBase : MinusBase);
        if (!S.Parts.IsValidIndex(I)) return;
        const auto& Type=S.Parts[I];
        const int32 Last=B.Modules.FindLastByPredicate([&](const FPBPart& M){return M.Type==Type;});
        if (Add && B.Modules.Num()<128) { S.Snapshot(); B.Modules.Add(FPBPart{Type}); }
        if (!Add && Last>=0) { S.Snapshot(); B.Modules.RemoveAt(Last); }
    }
    else if (Id>=BrushBase) Brush=Id-BrushBase;
}

bool APBHUD::PaintInput(APlayerController& PC)
{
    if (NameDialog || Overlay!=EOverlay::Editor || Pending || !PendingDeletePath.IsEmpty())
    {
        Painting=false;
        OrbitMouse.Reset();
        return NameDialog!=nullptr;
    }
    auto& S=*Boards();
    auto Press=[&](FKey K){return PC.WasInputKeyJustPressed(K);};
    if (Press(EKeys::PageUp)) BoardCommand(LayerUp);
    if (Press(EKeys::PageDown)) BoardCommand(LayerDown);
    if (Press(EKeys::V)) BoardCommand(View);
    if (Press(EKeys::Left)) S.Center.Y-=3;
    if (Press(EKeys::Right)) S.Center.Y+=3;
    if (Press(EKeys::Up)) S.Center.X+=3;
    if (Press(EKeys::Down)) S.Center.X-=3;
    if (PC.IsInputKeyDown(EKeys::LeftControl) || PC.IsInputKeyDown(EKeys::RightControl))
    {
        if (Press(EKeys::Z)) S.Undo(false);
        if (Press(EKeys::Y)) S.Undo(true);
        if (Press(EKeys::S)) BoardCommand(Save);
    }
    float X,Y;
    if (!PC.GetMousePosition(X,Y)) { OrbitMouse.Reset(); Painting=false; return false; }
    const FVector2D Mouse=FVector2D(X,Y)/Scale;
    const bool Inside=Mouse.X>=245 && Mouse.X<=Width-245 && Mouse.Y>=128 && Mouse.Y<=Height-66;
    if (S.SideView && PC.IsInputKeyDown(EKeys::MiddleMouseButton))
    {
        if (Press(EKeys::MiddleMouseButton))
        {
            OrbitMouse.Reset();
            if (Inside) OrbitMouse=Mouse;
        }
        if (OrbitMouse.IsSet())
        {
            Painting=false;
            const auto Delta=Mouse-OrbitMouse.GetValue();
            OrbitMouse=Mouse;
            BoardYaw=FMath::UnwindDegrees(BoardYaw+Delta.X*.4);
            BoardPitch=FMath::Clamp(BoardPitch+Delta.Y*.25,20.,75.);
            return true;
        }
    }
    else OrbitMouse.Reset();
    if (!Inside) { Painting=false; return false; }
    const FBoardProjection Projection(S.SideView,BoardYaw,BoardPitch);
    const FIntPoint P=S.Center+Projection.Pick((Mouse-Origin(Width,Height))/S.Zoom);
    const bool Right=PC.IsInputKeyDown(EKeys::RightMouseButton);
    if (!Right && !PC.IsInputKeyDown(EKeys::LeftMouseButton)) { Painting=false; return false; }
    return PaintCell(P,Right,Press(EKeys::LeftMouseButton) || Press(EKeys::RightMouseButton));
}

bool APBHUD::PaintCell(FIntPoint P,bool Right,bool Pressed)
{
    auto& S=*Boards();
    if (!Painting || Pressed)
    {
        if (!Pressed) return false;
        S.Snapshot();
        Painting=true;
        LastPaint=P;
        const auto* C=S.Draft.Tiles.Find({P.X,P.Y,S.Layer});
        Erasing=C && ((Brush==SocketTool && C->Socket) || (Brush==RollTool && C->Roll));
    }
    auto& Tiles=S.Draft.Tiles;
    auto Paint=[&](FIntPoint XY){
        const FIntVector Cell(XY.X,XY.Y,S.Layer);
        if (FMath::Max(FMath::Abs(Cell.X),FMath::Abs(Cell.Y))>512) return;
        if (Right || Brush==Rubber) { Tiles.Remove(Cell); return; }
        if (Brush==SocketTool || Brush==RollTool)
        {
            if (auto* C=Tiles.Find(Cell)) (Brush==SocketTool ? C->Socket : C->Roll)=!Erasing;
            return;
        }
        if (!S.Brushes.IsValidIndex(Brush) || (!Tiles.Contains(Cell) && Tiles.Num()>=4096)) return;
        const auto& Key=S.Brushes[Brush];
        const bool Start=Key==Lift(true),End=Key==Lift(false);
        for (const auto& E:Tiles)
            if (E.Key.X==Cell.X && E.Key.Y==Cell.Y &&
                ((End && E.Key.Z>Cell.Z) || (E.Value.Exit && E.Key.Z<Cell.Z)))
            {
                S.Notice=TEXT("终点上方必须留空，请先移走遮挡地块");
                return;
            }
        S.Notice.Reset();
        if (Start || End)
            for (auto& E:Tiles)
                if (E.Key!=Cell && ((Start && E.Value.Start) || (End && E.Value.Exit)))
                { E.Value.Surface=Deck; E.Value.Start=E.Value.Exit=false; }
        auto& C=Tiles.FindOrAdd(Cell);
        C.Surface=Key;
        C.Start=Start;
        C.Exit=End;
    };
    const auto Delta=P-LastPaint;
    const int32 Steps=FMath::Max(1,FMath::Max(FMath::Abs(Delta.X),FMath::Abs(Delta.Y)));
    for (int32 I=1;I<=Steps;++I)
        Paint(LastPaint+FIntPoint(FMath::RoundToInt(double(Delta.X)*I/Steps),FMath::RoundToInt(double(Delta.Y)*I/Steps)));
    LastPaint=P;
    return true;
}

void APBHUD::BoardScreen()
{
    auto& S=*Boards();
    const auto& B=S.Draft;
    const float Mid=Width*.5f,R=Width-225;
    Rect(0,0,Width,Height,FLinearColor(.005,.013,.025));
    auto Btn=[this](float X,float Y,float W,const FString& Text,int32 Id,bool Lit=false){
        Button(X,Y,W,36,Text,EAction::Board,Id,Lit);
    };
    Control(TEXT("Slot_Back"),EAction::Back);
    if (Overlay==EOverlay::Library)
    {
        const float L=Mid-405;
        Label(TEXT("独立关卡"),Mid,41,1.65,Aqua,true);
        Btn(L,90,150,TEXT("本机关卡"),LocalFiles,!S.BrowseOfficial);
        Btn(L+162,90,150,TEXT("官方模板"),Templates,S.BrowseOfficial);
        Control(TEXT("Slot_New"),EAction::Board,NewBoard);
        if (S.Files.IsEmpty()) Label(TEXT("暂无关卡。新建一关，或从官方模板复制。"),Mid,Height*.46,1.1,Grey,true);
        for (int32 I=S.Page*8;I<FMath::Min(S.Page*8+8,S.Files.Num());++I)
        {
            const auto& F=S.Files[I];
            const float Y=150+(I%8)*53;
            Rect(L,Y,810,46,FLinearColor(.016,.036,.055));
            Label(F.Title.Left(23),L+25,Y+23,1.05,FLinearColor::White,false,true);
            if (!F.Official) Button(L+440,Y+5,100,36,TEXT("删除"),EAction::DeleteBoard,I);
            Btn(L+555,Y+5,124,F.Official ? TEXT("编辑副本") : TEXT("编辑"),EditBase+I);
            Btn(L+690,Y+5,110,TEXT("游玩"),PlayBase+I,true);
        }
        if (S.Page>0) Btn(L,590,114,TEXT("上一页"),Prev);
        if (S.Page*8+8<S.Files.Num()) Btn(L+696,590,114,TEXT("下一页"),Next);
        Label(FString::Printf(TEXT("%d / %d    ·    共 %d 关"),S.Page+1,FMath::Max(1,(S.Files.Num()+7)/8),S.Files.Num()),Mid,607,1,Grey,true);
    }
    else
    {
        Label(TEXT("关卡编辑器"),148,39,1.32,Aqua,false,true);
        Btn(300,21,220,B.Title.Left(10)+(S.Dirty ? TEXT(" *") : TEXT("")),EditTitle);
        Control(TEXT("Slot_Hint"),EAction::Board,Hint);
        Control(TEXT("Slot_New"),EAction::Board,NewBoard);
        Control(TEXT("Slot_Library"),EAction::Library);
        Control(TEXT("Slot_Undo"),EAction::Board,Undo);
        Control(TEXT("Slot_Redo"),EAction::Board,Redo);
        Control(TEXT("Slot_Save"),EAction::Board,Save);
        Control(TEXT("Slot_Play"),EAction::Board,Play);
        Label(TEXT("地块"),26,99,1.2,Aqua,false,true);
        if (PalettePage>0) Btn(114,80,48,TEXT("<"),PrevBrush);
        if ((PalettePage+1)*BrushesPerPage<S.Brushes.Num()) Btn(170,80,48,TEXT(">"),NextBrush);
        for (int32 I=PalettePage*BrushesPerPage;I<FMath::Min((PalettePage+1)*BrushesPerPage,S.Brushes.Num());++I)
        {
            const auto& Key=S.Brushes[I];
            auto* Surface=S.Surfaces[Key].Get();
            const float Y=128+(I%BrushesPerPage)*42;
            FString Name=Surface->Label.ToString();
            if (Key==Lift(true)) Name=TEXT("起点");
            if (Key==Lift(false)) Name=TEXT("终点");
            Btn(24,Y,194,Name.Left(9),BrushBase+I,Brush==I);
            Rect(40,Y+13,10,10,Surface->Color);
        }
        Label(TEXT("地块附加项"),26,527,1.12,Aqua,false,true);
        Btn(24,550,194,TEXT("螺旋转座"),Socket,Brush==SocketTool);
        Btn(24,592,194,TEXT("滚压触点   R"),Roll,Brush==RollTool);
        Btn(24,650,194,TEXT("擦除"),Erase,Brush==Rubber);
        Label(TEXT("初始组件"),R,99,1.2,Aqua,false,true);
        if (PartPage>0) Btn(R+100,80,44,TEXT("<"),PrevPart);
        if (PartPage*6+6<S.Parts.Num()) Btn(R+154,80,44,TEXT(">"),NextPart);
        for (int32 I=PartPage*6;I<FMath::Min(PartPage*6+6,S.Parts.Num());++I)
        {
            const auto& Key=S.Parts[I];
            const auto* Spec=S.Types[Key].GetDefaultObject();
            const float Y=141+(I%6)*78;
            int32 Count=0;
            for (const auto& M:B.Modules) if (M.Type==Key) ++Count;
            Sprite(Spec->Sprite,R,Y-7,24);
            Label(Spec->Label.ToString().Left(9),R+33,Y-4,1);
            Btn(R,Y+18,58,TEXT("-"),MinusBase+I);
            Label(FString::FromInt(Count),R+98,Y+36,1.2,Aqua,true);
            Btn(R+140,Y+18,58,TEXT("+"),PlusBase+I);
        }
        if (B.Seal) Btn(R,625,198,TEXT("解除回转盘封印"),Seal);
        const auto O=Origin(Width,Height);
        const int32 Z=S.Zoom;
        Btn(Mid-202,80,70,TEXT("下层"),LayerDown);
        Label(FString::Printf(TEXT("第 %d 层"),S.Layer),Mid-72,99,1.05,Aqua,true);
        Btn(Mid-12,80,70,TEXT("上层"),LayerUp);
        Btn(Mid+78,80,132,S.SideView ? TEXT("切回俯视") : TEXT("斜侧视图"),View);
        float MX=0,MY=0;
        const bool Hover=GetOwningPlayerController()->GetMousePosition(MX,MY);
        const FBoardProjection Projection(S.SideView,BoardYaw,BoardPitch);
        const auto HitCell=Projection.Pick((FVector2D(MX,MY)/Scale-O)/Z);
        const FVector2D A=Projection.Col*(Z*.47),D=Projection.Row*(Z*.47);
        auto Outline=[&](FVector2D P,FLinearColor Color,float Weight)
        {
            Line(P-A-D,P+A-D,Color,Weight); Line(P+A-D,P+A+D,Color,Weight);
            Line(P+A+D,P-A+D,Color,Weight); Line(P-A+D,P-A-D,Color,Weight);
        };
        TOptional<FVector2D> HoverCenter;
        auto DrawCell=[&](int32 I,int32 J,int32 L,const FPBCell* C)
        {
            const FVector2D P=O+(Projection.Row*I+Projection.Col*J-FVector2D(0,(L-S.Layer)*Projection.Rise))*Z;
            if (P.X<245+Z*.7 || P.X>Width-245-Z*.7 || P.Y<128+Z*.5 || P.Y>Height-66-Z*.5) return;
            auto* Surface=C ? S.Surfaces.FindRef(C->Surface).Get() : nullptr;
            FLinearColor Tint=Surface ? Surface->Color : FLinearColor(.016,.032,.048);
            if (C && C->Start) Tint=Aqua;
            if (C && C->Exit) Tint=Gold;
            const bool Active=L==S.Layer;
            if (!Active) { Tint*=.48f; Tint.A=1.; }
            if (S.SideView)
            {
                if (C)
                {
                    const FVector2D Down(0,Z*Projection.Rise*(L>0 ? .375 : .085));
                    ActivePage->Face(P+(D.Y>0 ? D : -D)+Down,A,Down,Tint*.42f);
                    ActivePage->Face(P+(A.Y>0 ? A : -A)+Down,D,Down,Tint*.65f);
                    ActivePage->Face(P,A,D,Tint);
                }
                Outline(P,Active && C ? Aqua : FLinearColor(.045,.12,.16),Active && C ? 1.6f : 1.15f);
            }
            else Rect(P.X-A.X,P.Y+D.Y,A.X*2,-D.Y*2,Tint);
            if (Active && Hover && FIntPoint(I,J)==HitCell) HoverCenter=P;
            if (!C) return;
            FString Name=C->Start ? TEXT("起") : C->Exit ? TEXT("终") : Surface ? Surface->Label.ToString().Left(2) : TEXT("?");
            if (C->Surface==Deck) Name.Reset();
            const auto Ink=Tint.GetLuminance()>.36 ? FLinearColor::Black : FLinearColor::White;
            if (Surface && (C->Socket || Surface->Trait==EPBDeckTrait::Reverse)) Name+=Surface->TurnSign()>0 ? TEXT("顺") : TEXT("逆");
            if (C->Roll) Name+=Surface && Surface->Circuit==EPBCircuit::Switch ? TEXT("R+") : TEXT("R");
            if (!Active) Name+=FString::Printf(TEXT(" %d"),L);
            Label(Name,P.X,P.Y,FMath::Min(.95f,Z/(S.SideView ? 52.f : 42.f)),Ink,true);
        };
        const double HalfWidth=(Mid-245)/Z,HalfHeight=Height*.5/Z;
        const double Det=Projection.Row.X*Projection.Col.Y-Projection.Row.Y*Projection.Col.X;
        const int32 Rows=FMath::CeilToInt((HalfWidth*FMath::Abs(Projection.Col.Y)+HalfHeight*FMath::Abs(Projection.Col.X))/Det);
        const int32 Cols=FMath::CeilToInt((HalfWidth*FMath::Abs(Projection.Row.Y)+HalfHeight*FMath::Abs(Projection.Row.X))/Det);
        // Other floors provide context behind the editable plane, including its empty cells.
        TArray<FIntVector> Cells;
        int32 NextCell=0;
        auto DrawTile=[&](FIntVector Cell)
        {
            DrawCell(Cell.X-S.Center.X,Cell.Y-S.Center.Y,Cell.Z,B.Tiles.Find(Cell));
        };
        if (S.SideView)
        {
            B.Tiles.GetKeys(Cells);
            Cells.Sort([&](FIntVector Left,FIntVector Right)
            {
                if ((Left.Z==S.Layer)!=(Right.Z==S.Layer)) return Right.Z==S.Layer;
                if (Left.Z!=Right.Z) return Left.Z<Right.Z;
                return (Left.X-Right.X)*Projection.Row.Y+(Left.Y-Right.Y)*Projection.Col.Y<0;
            });
            while (NextCell<Cells.Num() && Cells[NextCell].Z!=S.Layer)
                DrawTile(Cells[NextCell++]);
        }
        for (int32 I=Rows;I>=-Rows;--I)
            for (int32 J=-Cols;J<=Cols;++J)
                DrawCell(I,J,S.Layer,S.SideView ? nullptr : B.Tiles.Find({S.Center.X+I,S.Center.Y+J,S.Layer}));
        while (NextCell<Cells.Num()) DrawTile(Cells[NextCell++]);
        if (HoverCenter.IsSet()) Outline(HoverCenter.GetValue(),Aqua,2);
        Label(S.SideView ? TEXT("中键拖动旋转    V 俯视    PgUp / PgDn 换层    仅编辑当前层    右键擦除    滚轮缩放    方向键平移")
            : TEXT("PgUp / PgDn 换层    V 切视角    仅编辑当前层    右键擦除    滚轮缩放    方向键平移"),Mid,Height-43,.87,Grey,true);
    }
    Label(S.Notice,Mid,Height-17,.93,Gold,true);
    if (Pending || NameDialog || !PendingDeletePath.IsEmpty())
    {
        Buttons.Reset();
        Rect(0,0,Width,Height,FLinearColor(0,0,0,.83));
        if (!PendingDeletePath.IsEmpty())
        {
            const auto* Target=S.Files.FindByPredicate([this](const FPBBoardFile& F){return F.Path==PendingDeletePath;});
            const FString Title=Target ? Target->Title.Left(32) : FPaths::GetBaseFilename(PendingDeletePath);
            Panel(Mid-315,Height*.5-118,630,222,Gold);
            Label(TEXT("删除本机关卡？"),Mid,Height*.5-79,1.45,Gold,true);
            Label(Title,Mid,Height*.5-36,1.12,FLinearColor::White,true);
            Label(TEXT("将永久删除此关卡文件，无法撤销。"),Mid,Height*.5+3,.98,Grey,true);
            Btn(Mid-153,Height*.5+39,140,TEXT("取消"),Cancel,true);
            Btn(Mid+13,Height*.5+39,140,TEXT("确认删除"),Confirm);
            return;
        }
        if (Pending)
        {
            Label(TEXT("放弃当前未保存的修改？"),Mid,Height*.5-65,1.2,FLinearColor::White,true);
            Btn(Mid-153,Height*.5,140,TEXT("取消"),Cancel);
            Btn(Mid+13,Height*.5,140,TEXT("放弃修改"),Confirm);
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBBoardProjectionTest,"PushBox.Game.BoardProjection",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPBBoardProjectionTest::RunTest(const FString&)
{
    for (double Yaw : {0.,24.,90.,135.,180.,-90.,-135.})
        for (double Pitch : {20.,32.,75.})
        {
            const FBoardProjection View(true,Yaw,Pitch);
            const auto Point=View.Row*3.49-View.Col*2.49;
            TestTrue(TEXT("Rotated cell near corner"),View.Pick(Point)==FIntPoint(3,-2));
            TestTrue(TEXT("Across row edge"),View.Pick(Point+View.Row*.02)==FIntPoint(4,-2));
        }
    TestTrue(TEXT("Top view ignores orbit"),FBoardProjection(false,135.,20.).Pick({2,-3})==FIntPoint(3,2));
    return true;
}
#endif
