#include "Player/PBBox.h"
#include "Equipment/PBModule.h"

void APBBox::Accepted(EPBOperation Op,int32 Item,int32 Value,bool WasSettled)
{
    if (Publication==EPBPublishPhase::Recording)
    {
        Run.Inputs.Add(FPBRecordedInput{RunFrame,Op,Item,Value});
        return;
    }
    if (Publication!=EPBPublishPhase::Verifying || !Run.Inputs.IsValidIndex(Cursor)) return;
    const auto& Expected=Run.Inputs[Cursor];
    if (Expected.Frame!=RunFrame || Expected.Op!=Op || Expected.Item!=Item || Expected.Value!=Value) return;
    ++Cursor;
    if (bRecheck) return;
    if (Op==EPBOperation::Fire) DescribeAction(Item,WasSettled);
    else bNewStage=true;
}

void APBBox::DescribeAction(int32 Id,bool WasSettled)
{
    const auto& Items=Stock->Items();
    if (bNewStage)
    {
        auto& Stage=Run.Stages.AddDefaulted_GetRef();
        Stage.Stop=FString::Printf(TEXT("第 %d 次装配  ·  %s"),Run.Stages.Num(),
            Under()==Room->StartTile ? TEXT("起点") : TEXT("改装地块"));
        Stage.Faces.SetNum(6);
        const int32 Compass[]={0,2,1,3,4,5};
        for (int32 I=0;I<Items.Num();++I)
        {
            const auto& Part=Items[I];
            if (Part.Face<0) continue;
            FString Code=FString::FromInt(I+1);
            if (Part.Spec()->IsA<UPBRoller>()) Code+=RollerHeading(Part.Face,Part.MountTurns);
            for (int32 Side=0;Side<6;++Side)
                if (FaceNormal(Part.Face).Equals(Normal(Compass[Side]),.01)) Stage.Faces[Side]=Code;
        }
        bNewStage=false;
    }
    const auto& Part=Items[Id];
    const auto* Spec=Part.Spec();
    const FString Side=FaceName(Part.Face);
    FString Action;
    if (Spec->IsA<UPBThruster>())
    {
        int32 Axis=0;
        while (Axis<5 && !FaceNormal(Part.Face).Equals(-Normal(Axis),.01)) ++Axis;
        Action=FString(TEXT("向"))+DirectionName(Axis)+TEXT("推进");
    }
    else if (Spec->IsA<UPBRoller>())
        Action=TEXT("向")+RollerHeading(Part.Face,Part.MountTurns)+TEXT("翻滚");
    else if (Spec->IsA<UPBGyro>())
        Action=Under() && Under()->Surface->TurnSign()<0 ? TEXT("逆时针回转") : TEXT("顺时针回转");
    else if (Spec->IsA<UPBVault>()) Action=TEXT("向")+Side+TEXT("跨隙");
    else if (Spec->IsA<UPBMagnet>()) Action=TEXT("向")+Side+TEXT("磁引");
    else Action=TEXT("启动")+Side+TEXT("面的")+Spec->Label.ToString();

    if (LastAction>0 && !WasSettled)
    {
        const double Seconds=(RunFrame-LastAction)*FixedStep*2.;
        const FString Height=Room->bLayered ? FString::Printf(TEXT("高度 %.2f 时"),Pos.Z) : FString();
        Action=FString::Printf(TEXT("约 %.2f 秒后，%s%s"),Seconds,*Height,*Action);
    }
    else if (LastAction>0) Action=TEXT("停稳并等冷却结束后，")+Action;
    Run.Stages.Last().Steps.Add(MoveTemp(Action));
    LastAction=RunFrame;
}

void APBBox::VerifyFrames()
{
    // Bound work per render frame so a long run can be cancelled. Only accepted
    // actions advance Cursor, including several refits on the same simulation step.
    for (int32 Budget=480;Budget>0;--Budget)
    {
        while (Run.Inputs.IsValidIndex(Cursor) && Run.Inputs[Cursor].Frame==RunFrame)
        {
            const int32 Before=Cursor;
            const auto& A=Run.Inputs[Cursor];
            switch (A.Op)
            {
                case EPBOperation::Fit: Fit(A.Item,A.Value); break;
                case EPBOperation::Align: AlignRoller(A.Item,A.Value); break;
                case EPBOperation::Fire: Fire(A.Item); break;
            }
            if (Cursor==Before) { EndVerification(false); return; }
        }
        SimulateFrame();
        if (State==EPBPhase::Complete || RunFrame>=Run.FinishFrame)
        {
            EndVerification(State==EPBPhase::Complete && RunFrame==Run.FinishFrame && Cursor==Run.Inputs.Num());
            return;
        }
    }
}

void APBBox::EndVerification(bool Passed,bool Cancelled)
{
    auto* Boards=GetGameInstance()->GetSubsystem<UPBBoards>();
    State=EPBPhase::Complete;
    Publication=EPBPublishPhase::Failed;
    LastFeedback=TEXT("验证未完成，原文件未更改");
    MessageUntil=TNumericLimits<double>::Max();
    if (Cancelled) { LastFeedback=TEXT("已取消回放，原文件未更改"); return; }
    if (!Passed || Run.Stages.IsEmpty())
    {
        if (bRecheck)
        {
            Boards->Snapshot();
            Boards->Draft.Solution={};
            LastFeedback=TEXT("回放未能通关，当前草稿需重新发布。原文件未更改");
        }
        return;
    }
    if (!bRecheck)
    {
        Run.Stages.Last().Steps.Last()+=TEXT("，抵达终点");
        for (const auto& Item:Stock->Items()) Run.ItemTypes.Add(Item.Type->GetPathName());
        Run.Layout=Boards->Playing.LayoutKey();
        if (Boards->Draft.LayoutKey()!=Run.Layout) return;
        Boards->Snapshot();
        Boards->Draft.Solution=MoveTemp(Run);
        if (!Boards->SaveDraft())
        {
            LastFeedback=TEXT("验证通过，保存失败。请返回编辑器重新保存");
            return;
        }
        Boards->Playing=Boards->Draft;
    }
    Publication=EPBPublishPhase::Passed;
    LastFeedback=bRecheck ? TEXT("录制操作已再次通关") : TEXT("已保存到本机关卡。返回编辑器可修改攻略");
}
