#include "UI/PBHUD.h"
#include "UI/PBScreen.h"
#include "Player/PBBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

void APBHUD::OpenGuide(const APBBox& Box)
{
    Overlay=EOverlay::Guide;
    const APBRoom* Room=Box.Floor();
    const FString Id=Room->FloorId.ToString()+(Room->bHard ? TEXT("_Hard") : TEXT(""));
    if (GuideRoom.Get()==Room && GuideId==Id && !GuidePages.IsEmpty()) return;
    GuideRoom=Room;
    GuideId=Id;
    GuidePages.Reset();
    GuideIndex=0;
    int32 Number=1;
    auto AddStage=[&](const FString& Stop,const TArray<FString>& Faces,const TArray<FString>& Steps)
    {
        constexpr int32 Capacity=7;
        for (int32 I=0;I<Steps.Num();)
        {
            FGuidePage& Sheet=GuidePages.AddDefaulted_GetRef();
            Sheet.Stop=Stop;
            Sheet.Faces=Faces;
            Sheet.First=Number;
            Sheet.bContinued=I>0;
            int32 End=FMath::Min(I+Capacity,Steps.Num());
            // Keep a timed combination together, including its first input.
            while (End<Steps.Num() && End>I+1 && Steps[End].StartsWith(TEXT("约 "))) --End;
            while (I<End) { Sheet.Steps.Add(Steps[I++]); ++Number; }
        }
    };
    FString File;
    TSharedPtr<FJsonObject> Book;
    const TArray<TSharedPtr<FJsonValue>>* Stages=nullptr;

    if (!Room->bIndependent && !Room->bCustomBoard && FFileHelper::LoadFileToString(File,*(FPaths::ProjectDir()/TEXT("Design/Guides.json"))) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(File),Book) && Book.IsValid() &&
        Book->TryGetArrayField(Id,Stages))
    {
        for (const auto& Value:*Stages)
        {
            const auto Stage=Value->AsObject();
            TArray<FString> Faces,Steps;
            FString Stop;
            if (Stage && Stage->TryGetStringField(TEXT("stop"),Stop) &&
                Stage->TryGetStringArrayField(TEXT("faces"),Faces) && Faces.Num()==6 &&
                Stage->TryGetStringArrayField(TEXT("steps"),Steps))
                AddStage(Stop,Faces,Steps);
        }
    }
    if (Room->bIndependent || Room->bCustomBoard)
    {
        for (const auto& Stage:Boards()->ActiveGuide.Stages)
            AddStage(Stage.Stop,Stage.Faces,Stage.Steps);
    }
    if (GuidePages.IsEmpty() || (Room->bIndependent && !Room->Hint.IsEmpty()))
    {
        // Player-authored boards retain their own free-form hint.
        TArray<FString> Lines,Rows;
        Room->Hint.ToString().ParseIntoArrayLines(Lines,true);
        for (const FString& LineText:Lines)
            for (int32 I=0;I<LineText.Len();I+=24) Rows.Add(LineText.Mid(I,24));
        if (Rows.IsEmpty()) Rows.Add(TEXT("本关暂无攻略"));
        AddStage(TEXT("关卡提示"),{},Rows);
    }
}

void APBHUD::ChangeGuidePage(int32 Delta)
{
    GuideIndex=FMath::Clamp(GuideIndex+Delta,0,GuidePages.Num()-1);
}

void APBHUD::Guide(const APBBox& Box)
{
    if (!GuidePages.IsValidIndex(GuideIndex)) return;
    const auto& Sheet=GuidePages[GuideIndex];
    const FLinearColor Edge(.067,.19,.25),Cyan(.22,.90,.91),Muted(.52,.67,.71),Gold(1,.75,.30);
    const float X=Width*.5f-560,Y=Height*.5f-305;
    Rect(0,0,Width,Height,FLinearColor(0,0,0,.73));
    Panel(X,Y,1120,610,Edge);
    FVector2D P,S;
    if (ActivePage->Place(TEXT("Slot_Heading"),P,S))
    {
        ActivePage->GetWidgetFromName(TEXT("Slot_Heading"))->SetRenderTranslation({0,-197});
        if (auto* Heading=Cast<UTextBlock>(ActivePage->GetWidgetFromName(TEXT("Text_Heading"))))
        {
            const FString Caption=(Box.Floor()->bHard ? FString(TEXT("困难攻略 · ")) : FString(TEXT("本层攻略 · ")))+Box.Floor()->Title.ToString();
            if (Heading->GetText().ToString()!=Caption) Heading->SetText(FText::FromString(Caption));
        }
    }
    Rect(X+28,Y+65,1064,1,Edge);
    const bool Diagram=Sheet.Faces.Num()==6;
    if (Diagram)
    {
        Rect(X+515,Y+88,1,428,Edge);
        Label(Sheet.Stop+(Sheet.bContinued ? TEXT("  ·  沿用上页") : TEXT("")),X+258,Y+102,1.13,Cyan,true);
        // Compass in plan view, with the two horizontal faces below it.
        const FVector2D Offset[]={{413,260},{258,346},{103,260},{258,174},{180,444},{336,444}};
        const TCHAR* Names[]={TEXT("东面"),TEXT("南面"),TEXT("西面"),TEXT("北面"),TEXT("顶面"),TEXT("底面")};
        for (int32 I=0;I<6;++I)
        {
            const float A=X+Offset[I].X,B=Y+Offset[I].Y;
            const FString& Part=Sheet.Faces[I];
            const bool Used=!Part.IsEmpty();
            Panel(A-75,B-40,150,80,Used ? Cyan : Edge,Used);
            Label(Names[I],A,B-22,.87,Used ? Cyan : Muted,true);
            if (!Used) { Label(TEXT("—"),A,B+10,1,Muted,true); continue; }
            const int32 Key=FCString::Atoi(*Part)-1;
            const auto& Types=Boards()->ActiveGuide.ItemTypes;
            const auto* Spec=Types.IsValidIndex(Key) ? Boards()->Types.FindRef(Types[Key]).GetDefaultObject() : nullptr;
            if (Spec) Sprite(Spec->Sprite,A-54,B-10,36);
            const FString Name=Spec ? Spec->Label.ToString() : FString();
            const FString Heading=Part.Mid(FString::FromInt(Key+1).Len());
            const FString Arrow=Heading.IsEmpty() ? FString() : FString(TEXT("箭头朝"))+Heading;
            Label(Name,A+22,B+(Arrow.IsEmpty()?8:0),.94,FLinearColor::White,true);
            Label(Arrow,A+22,B+22,.88,Gold,true);
        }
        Label(TEXT("方块"),X+258,Y+248,1.18,FLinearColor::White,true);
        Label(TEXT("按罗盘装配"),X+258,Y+278,.88,Muted,true);
        Label(TEXT("空位无需安装   ·   翻滚箭头按图调整"),X+258,Y+508,.88,Muted,true);
    }
    const float Left=X+(Diagram ? 549 : 265);
    Label(Diagram ? TEXT("操作步骤") : TEXT("关卡提示"),Left,Y+102,1.15,Cyan,false,true);
    if (Diagram) Label(TEXT("时间间隔按 0.5× 速率计算"),X+893,Y+102,.88,Gold,true);
    for (int32 I=0;I<Sheet.Steps.Num();++I)
    {
        const float Row=Y+154+I*48;
        Label(FString::Printf(TEXT("%02d"),Sheet.First+I),Left+15,Row,1,Cyan,true);
        const FString& Line=Sheet.Steps[I];
        if (Diagram && Line.Len()>24)
        {
            Label(Line.Left(24),Left+46,Row-11,.85,FLinearColor::White,false,true);
            Label(Line.Mid(24),Left+46,Row+11,.85,FLinearColor::White,false,true);
        }
        else Label(Line,Left+46,Row,1,FLinearColor::White,false,true);
    }
    if (Diagram)
    {
        Label(TEXT("推进方向与喷口相反。未标时间时，停稳后再行动。"),Left,Y+478,.85,Muted,false,true);
        const auto* Next=GuidePages.IsValidIndex(GuideIndex+1) ? &GuidePages[GuideIndex+1] : nullptr;
        Label(Next && Next->Faces.IsEmpty() ? TEXT("下一页是作者提示") : Next ? (Next->bContinued ? TEXT("下一页继续操作，无需改装") : TEXT("到达装配位置后，按下一页改装")) : TEXT("连续推进时逐格操作，计时从上一次动作开始。"),
              Left,Y+508,.87,Cyan,false,true);
    }
    Rect(X+28,Y+534,1064,1,Edge);
    Button(X+30,Y+552,148,38,TEXT("返回菜单"),EAction::Menu);
    if (GuideIndex>0) Button(X+325,Y+552,128,38,TEXT("上一页"),EAction::Page,-1);
    Label(FString::Printf(TEXT("%d  /  %d"),GuideIndex+1,GuidePages.Num()),X+560,Y+571,1,Cyan,true);
    if (GuideIndex+1<GuidePages.Num()) Button(X+667,Y+552,128,38,TEXT("下一页"),EAction::Page,1);
    Button(X+942,Y+552,148,38,TEXT("继续游戏"),EAction::Resume,0,true);
}
