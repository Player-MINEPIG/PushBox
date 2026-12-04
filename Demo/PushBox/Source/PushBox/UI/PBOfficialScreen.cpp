#include "UI/PBHUD.h"
#include "Boards/PBBoards.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr int32 Rows=7;
    enum { Open, Close, Normal, Hard, Previous, NextPage, Insert, Accept, Cancel, RowBase=100 };
    enum { Load, Write, MoveRow };
    const FLinearColor Cyan(.14,.86,.86),Muted(.66,.78,.85),Gold(1,.68,.19);
}

void APBHUD::OfficialScreen()
{
    const auto& Floors=CatalogCampaign()->Floors;
    const float L=Width/2-440;
    auto Btn=[&](float X,float Y,float W,const FString& Text,int32 Id,bool Lit=false)
    {
        Button(L+X,Y,W,38,Text,EAction::Official,Id,Lit);
    };
    Label(TEXT("编辑官方关卡"),L,41,1.5,Cyan,false,true);
    Btn(725,22,155,TEXT("返回绘制"),Close);
    Btn(0,80,122,TEXT("普通"),Normal,!bOfficialHard);
    Btn(132,80,122,TEXT("困难"),Hard,bOfficialHard);
    Btn(620,80,260,TEXT("按关号插入当前草稿"),Insert,true);
    Label(TEXT("当前草稿  ")+Boards()->Draft.Title.Left(15),L+280,99,1,Gold,false,true);
    Label(TEXT("拖动左侧关号排序，跨页可点「移至」。普通和困难一起移动。写入只修改所选难度。"),L,148,.95,Muted,false,true);
    const int32 First=OfficialPage*Rows;
    for (int32 I=First;I<FMath::Min(First+Rows,Floors.Num());++I)
    {
        const auto& F=Floors[I];
        const float Y=178+56*(I-First);
        const int32 Id=RowBase+3*(I-First);
        Rect(L,Y,880,46,I==DropRow ? FLinearColor(.04,.31,.33) : FLinearColor(.03,.07,.1));
        Label(FString::Printf(TEXT("≡   %02d"),I+1),L+50,Y+23,1.1,Cyan,true);
        Label(F.Available[bOfficialHard] ? F.Name[bOfficialHard].Left(18) : FString(TEXT("待补做")),L+116,Y+23,1.05,Muted,false,true);
        if (F.Available[bOfficialHard]) Btn(438,Y+4,112,TEXT("打开"),Id+Load);
        Btn(566,Y+4,174,F.Available[bOfficialHard] ? TEXT("用草稿覆盖") : TEXT("用草稿补上"),Id+Write);
        Btn(756,Y+4,114,TEXT("移至…"),Id+MoveRow);
    }
    if (First>0) Btn(0,582,124,TEXT("上一页"),Previous);
    if (First+Rows<Floors.Num()) Btn(756,582,124,TEXT("下一页"),NextPage);
    Label(FString::Printf(TEXT("%d / %d"),OfficialPage+1,FMath::DivideAndRoundUp(Floors.Num(),Rows)),Width/2,601,1,Cyan,true);
    Label(TEXT("战役沿用玩家组件库。右侧数量只用于独立试玩和全解锁提前跳关补足。"),Width/2,648,.94,Muted,true);
    Label(Boards()->Notice,Width/2,683,.95,Gold,true);
    if (OfficialEdit==EOfficialEdit::None) return;
    Buttons.Reset();
    Rect(0,0,Width,Height,FLinearColor(0,0,0,.91));
    if (NameDialog)
    {
        Label(FString::Printf(TEXT("输入目标关号（1 至 %d），回车继续"),Floors.Num()+int32(OfficialEdit==EOfficialEdit::Insert)),Width/2,212,1.16,Cyan,true);
        return;
    }
    const FString Difficulty=bOfficialHard ? TEXT("困难") : TEXT("普通");
    const FString Target=Difficulty+FString::Printf(TEXT("第 %d 关"),TargetRow+1);
    FString Prompt;
    switch (OfficialEdit)
    {
    case EOfficialEdit::Load: Prompt=TEXT("打开")+Target+TEXT("？当前未保存的草稿将丢失。"); break;
    case EOfficialEdit::Insert: Prompt=TEXT("插入到")+Target+TEXT("？原关卡及之后的关卡顺延，另一难度留空。"); break;
    case EOfficialEdit::Write: Prompt=TEXT("将当前草稿写入")+Target+TEXT("？已有内容将被覆盖。"); break;
    case EOfficialEdit::Move: Prompt=FString::Printf(TEXT("将第 %d 关的两个难度一起移至第 %d 关？"),SourceRow+1,TargetRow+1); break;
    default: return;
    }
    Label(Prompt,Width/2,308,1.16,FLinearColor::White,true);
    if (OfficialEdit!=EOfficialEdit::Load)
        Label(TEXT("确认后立即修改项目中的官方战役。绘制撤销仅对草稿有效。"),Width/2,363,.96,Gold,true);
    Btn(254,410,162,TEXT("取消"),Cancel);
    Btn(464,410,162,TEXT("确认"),Accept,true);
}

void APBHUD::OfficialNumber(const FString& Value)
{
    int32 N=0;
    const int32 Count=CatalogCampaign()->Floors.Num()+int32(OfficialEdit==EOfficialEdit::Insert);
    if (Value.Len()>9 || !Value.IsNumeric() || !LexTryParseString(N,*Value) || N<1 || N>Count)
    {
        Boards()->Notice=FString::Printf(TEXT("请输入 1 至 %d 的整数关号"),Count);
        OfficialEdit=EOfficialEdit::None;
        return;
    }
    TargetRow=N-1;
}

void APBHUD::OfficialCommand(int32 Id)
{
    auto& S=*Boards();
    if (!S.CanEditOfficial() || Overlay!=EOverlay::Editor || NameDialog) return;
    const auto& Floors=CatalogCampaign()->Floors;
    Buttons.Reset();
    S.Notice.Reset();
    if (Id==Open) { bOfficial=true; Painting=false; return; }
    if (!bOfficial) return;
    if (Id==Close || Id==Cancel) { Back(); return; }
    if (Id==Normal || Id==Hard) bOfficialHard=Id==Hard;
    if (Id==Previous || Id==NextPage) OfficialPage+=Id==Previous ? -1 : 1;
    if (Id==Insert)
    {
        OfficialEdit=EOfficialEdit::Insert;
        SourceRow=INDEX_NONE;
        TargetRow=Floors.Num();
        RenameBoard(false);
        return;
    }
    if (Id>=RowBase)
    {
        SourceRow=TargetRow=OfficialPage*Rows+(Id-RowBase)/3;
        if (!Floors.IsValidIndex(SourceRow)) return;
        switch ((Id-RowBase)%3)
        {
        case MoveRow: OfficialEdit=EOfficialEdit::Move; RenameBoard(false); return;
        case Write: OfficialEdit=EOfficialEdit::Write; return;
        case Load: OfficialEdit=EOfficialEdit::Load; if (S.Dirty) return; Id=Accept; break;
        }
    }
    if (Id!=Accept || OfficialEdit==EOfficialEdit::None) return;
    if (OfficialEdit==EOfficialEdit::Load)
    {
        FPBBoard Board;
        if (UPBBoards::ReadFloor(Floors[SourceRow],bOfficialHard,Board))
        {
            S.Edit(MoveTemp(Board),{});
            S.Notice=FString::Printf(TEXT("已打开%s第 %d 关 · 保存写到本机，回到「编辑官方关卡」可写入战役"),bOfficialHard ? TEXT("困难") : TEXT("普通"),SourceRow+1);
            bOfficial=false;
        }
        else S.Notice=TEXT("读取官方关卡失败");
    }
    else if (S.WriteOfficial(SourceRow,TargetRow,bOfficialHard,OfficialEdit==EOfficialEdit::Move))
        OfficialPage=TargetRow/Rows;
    OfficialEdit=EOfficialEdit::None;
}

bool APBHUD::DragOfficial(APlayerController& PC)
{
    if (OfficialEdit!=EOfficialEdit::None || !Boards()->CanEditOfficial()) return false;
    float X,Y;
    if (!PC.GetMousePosition(X,Y)) { DragRow=DropRow=INDEX_NONE; return false; }
    return OfficialPointer(FVector2D(X,Y)/Scale,PC.WasInputKeyJustPressed(EKeys::LeftMouseButton),
        PC.IsInputKeyDown(EKeys::LeftMouseButton));
}

bool APBHUD::OfficialPointer(FVector2D Point,bool Pressed,bool Down)
{
    const float X=Point.X-Width/2+440,Y=Point.Y-178;
    const int32 Row=Y>=0 && Y<Rows*56 && X>=0 && X<880 ? OfficialPage*Rows+int32(Y/56) : INDEX_NONE;
    if (Pressed && X<108) DragRow=Row;
    const auto& Floors=CatalogCampaign()->Floors;
    if (!Floors.IsValidIndex(DragRow)) return false;
    DropRow=Row;
    if (!Down)
    {
        if (Floors.IsValidIndex(Row) && Row!=DragRow)
        {
            SourceRow=DragRow;
            TargetRow=Row;
            OfficialEdit=EOfficialEdit::Move;
            Buttons.Reset();
        }
        DragRow=DropRow=INDEX_NONE;
    }
    return true;
}
