#include "UI/PBHUD.h"
#include "HAL/FileManager.h"
#include "Boards/PBBoards.h"
#include "Game/PBGameMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SOverlay.h"

namespace
{
    enum Command
    {
        OpenEditor=1,LocalFiles,Templates,NewBoard,Save,Play,Undo,Redo,EditTitle,Hint,Seal,
        Prev,Next,PrevBrush,NextBrush,PrevPart,NextPart,Erase,Socket,Roll,Confirm,Cancel,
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
        B.Tiles.Add({0,0},FPBCell{Lift(true),true});
        B.Tiles.Add({1,0},FPBCell{Deck});
        B.Tiles.Add({2,0},FPBCell{Lift(false),false,true});
        B.Modules.Add(FPBPart{UPBThruster::StaticClass()->GetPathName()});
        return B;
    }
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
    auto* View=GetWorld()->GetGameViewport();
    if (!View || NameDialog) return;
    auto& B=Boards()->Draft;
    TSharedPtr<SEditableTextBox> Field;
    NameDialog=SNew(SOverlay)
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SBorder).Padding(22)
            [
                SNew(SBox).WidthOverride(480)
                [
                    SAssignNew(Field,SEditableTextBox)
                    .Text(FText::FromString(EditHint ? B.Hint : B.Title))
                    .SelectAllTextWhenFocused(true)
                    .RevertTextOnEscape(true)
                    .OnTextCommitted_Lambda([Weak=TWeakObjectPtr<APBHUD>(this),EditHint](const FText& Text,ETextCommit::Type How){
                        auto* H=Weak.Get();
                        if (!H || !H->NameDialog) return;
                        auto* S=H->Boards();
                        if (How==ETextCommit::OnEnter)
                        {
                            S->Snapshot();
                            (EditHint ? S->Draft.Hint : S->Draft.Title)=Text.ToString().TrimStartAndEnd().Left(EditHint ? 512 : 32);
                        }
                        auto Widget=H->NameDialog.ToSharedRef();
                        H->NameDialog.Reset();
                        H->GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Widget);
                        FSlateApplication::Get().SetAllUserFocusToGameViewport();
                    })
                ]
            ]
        ];
    View->AddViewportWidgetContent(NameDialog.ToSharedRef(),50);
    FSlateApplication::Get().SetKeyboardFocus(Field);
}

void APBHUD::BoardCommand(int32 Id)
{
    auto& S=*Boards();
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
        UGameplayStatics::OpenLevelBySoftObjectPtr(this,Campaign->Floors[0].Map,true,TEXT("PBLocal=1"));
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
    if (NameDialog) return true;
    if (Overlay!=EOverlay::Editor || Pending) { Painting=false; return false; }
    auto& S=*Boards();
    auto Press=[&](FKey K){return PC.WasInputKeyJustPressed(K);};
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
    if (!PC.GetMousePosition(X,Y) || X/Scale<245 || X/Scale>Width-245 || Y/Scale<94 || Y/Scale>Height-66)
    { Painting=false; return false; }
    const auto D=(FVector2D(X,Y)/Scale-Origin(Width,Height))/S.Zoom;
    const FIntPoint P=S.Center+FIntPoint(FMath::RoundToInt(-D.Y),FMath::RoundToInt(D.X));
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
        const auto* C=S.Draft.Tiles.Find(P);
        Erasing=C && ((Brush==SocketTool && C->Socket) || (Brush==RollTool && C->Roll));
    }
    auto& Tiles=S.Draft.Tiles;
    auto Paint=[&](FIntPoint Cell){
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
    Button(22,21,96,36,TEXT("返回"),EAction::Back);
    if (Overlay==EOverlay::Library)
    {
        const float L=Mid-405;
        Label(TEXT("独立关卡"),Mid,41,1.65,Aqua,true);
        Btn(L,90,150,TEXT("本机关卡"),LocalFiles,!S.BrowseOfficial);
        Btn(L+162,90,150,TEXT("官方模板"),Templates,S.BrowseOfficial);
        Btn(L+680,90,130,TEXT("新建关卡"),NewBoard);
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
        Btn(530,21,92,TEXT("提示"),Hint);
        Btn(Width-564,21,82,TEXT("新建"),NewBoard);
        Button(Width-472,21,96,36,TEXT("打开"),EAction::Library);
        Btn(Width-366,21,74,TEXT("撤销"),Undo);
        Btn(Width-282,21,74,TEXT("重做"),Redo);
        Btn(Width-198,21,82,TEXT("保存"),Save);
        Btn(Width-106,21,84,TEXT("试玩"),Play,true);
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
        Btn(24,550,194,TEXT("转座   @"),Socket,Brush==SocketTool);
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
        const int32 Rows=FMath::FloorToInt((Height*.5-81)/Z-.5);
        const int32 Cols=FMath::FloorToInt((Mid-245)/Z-.5);
        float MouseX=0,MouseY=0;
        const bool Hover=GetOwningPlayerController()->GetMousePosition(MouseX,MouseY);
        for (int32 I=-Rows;I<=Rows;++I)
            for (int32 J=-Cols;J<=Cols;++J)
            {
                const float X=O.X+J*Z,Y=O.Y-I*Z;
                const auto* C=B.Tiles.Find(S.Center+FIntPoint(I,J));
                const auto* Surface=C ? S.Surfaces.FindRef(C->Surface).Get() : nullptr;
                FLinearColor Tint=Surface ? Surface->Color : FLinearColor(.016,.032,.048);
                if (C && C->Start) Tint=Aqua;
                if (C && C->Exit) Tint=Gold;
                if (Hover && FMath::Abs(MouseX/Scale-X)<Z*.5 && FMath::Abs(MouseY/Scale-Y)<Z*.5)
                {
                    Rect(X-Z*.5,Y-Z*.5,Z-2,Z-2,Aqua);
                    Rect(X-Z*.5+2,Y-Z*.5+2,Z-6,Z-6,Tint);
                }
                else Rect(X-Z*.5,Y-Z*.5,Z-2,Z-2,Tint);
                if (!C) continue;
                FString Name=C->Start ? TEXT("起") : C->Exit ? TEXT("终") : Surface ? Surface->Label.ToString().Left(2) : TEXT("?");
                if (C->Surface==Deck) Name.Reset();
                const bool RollSwitch=C->Roll && Surface && Surface->Circuit==EPBCircuit::Switch;
                const FString Marks=FString(C->Socket ? TEXT("@") : TEXT(""))+(RollSwitch ? TEXT("R+") : C->Roll ? TEXT("R") : TEXT(""));
                const auto Ink=Tint.GetLuminance()>.36 ? FLinearColor::Black : FLinearColor::White;
                Label(Name,X,Y-(Marks.IsEmpty()?0:Z*.15),FMath::Min(1.f,Z/42.f),Ink,true);
                Label(Marks,X,Y+Z*.22,FMath::Min(.9f,Z/45.f),Ink,true);
            }
        Label(TEXT("左键绘制    右键擦除    滚轮缩放    方向键平移    点击名称改名"),Mid,Height-43,.87,Grey,true);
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
        Label(Pending ? TEXT("放弃当前未保存的修改？") : TEXT("输入内容后按回车确认，Esc 取消"),Mid,Height*.5-65,1.2,FLinearColor::White,true);
        if (Pending)
        {
            Btn(Mid-153,Height*.5,140,TEXT("取消"),Cancel);
            Btn(Mid+13,Height*.5,140,TEXT("放弃修改"),Confirm);
        }
    }
}
