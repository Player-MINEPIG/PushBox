#pragma once
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Dom/JsonValue.h"
#include "Player/PBBox.h"

namespace PBFlightReplay
{
inline bool Fly(FAutomationTestBase& Test, APBBox& Box, const TArray<TSharedPtr<FJsonValue>>& Actions)
{
    static const TCHAR* Names[]={TEXT("东"),TEXT("南"),TEXT("西"),TEXT("北")};
    static const FIntPoint Vectors[]={{1,0},{0,1},{-1,0},{0,-1}};
    auto Tick=[&](int32 Count){ for (int32 I=0;I<Count;++I) Box.Tick(1.f/120.f); };
    auto Fit=[&](int32 Item,const TCHAR* Side) -> int32
    {
        for (int32 F=0;F<6;++F)
            if (Box.FaceName(F)==Side)
            {
                Box.Fit(Item,F);
                Test.TestEqual(TEXT("Refit at service bay"),Box.Inventory()->OnFace(F),Item);
                return F;
            }
        return INDEX_NONE;
    };
    const auto FloorName=Box.Floor()->FloorId.ToString();
    if (FloorName.EndsWith(TEXT("_Vertical")))
    {
        Test.TestEqual(TEXT("Both difficulties inherit all six parts"),Box.Inventory()->Items().Num(),6);
        if (Box.Inventory()->Items().Num()!=6) return false;
        Test.TestTrue(TEXT("Second jet is carried as item six"),Box.Inventory()->Items()[5].Spec()->IsA<UPBThruster>());
        if (FloorName==TEXT("26_Vertical"))
        {
            Test.TestEqual(TEXT("New jet awaits manual fitting"),Box.Inventory()->Items()[5].Face,INDEX_NONE);
            Test.TestTrue(TEXT("Existing equipment survives the chapter boundary"),Box.Inventory()->Items()[0].Face!=INDEX_NONE);
        }
    }
    if (FloorName==TEXT("27_Vertical") && Box.Floor()->bHard)
    {
        const int Face=Fit(1,TEXT("东"));
        for (int Turn=0;Turn<4;++Turn)
            if (Box.RollerHeading(Face,Turn)==TEXT("上")) Box.AlignRoller(1,Turn);
        Box.Fire(1); Tick(20);
        Test.TestTrue(TEXT("Opposing walls prevent motion and rotation"),Box.Settled() &&
            Box.FaceName(Face)==TEXT("东") && Box.Feedback().Contains(TEXT("夹住")));
        Box.Restart(); Tick(125);
    }
    if (FloorName==TEXT("28_Vertical") && !Box.Floor()->bHard)
    {
        Test.TestFalse(TEXT("Lower landing cannot skip the wall-top beacon"),Box.Floor()->ExitUnlocked());
    }
    if (FloorName==TEXT("26_Vertical"))
    {
        Fit(0,TEXT("下"));
        Box.Fire(0); Tick(96);
        Test.TestTrue(TEXT("Bottom jet clears a one-level ledge"),!Box.TileHere() && Box.GetActorLocation().Z>145.);
        Tick(160);
        Test.TestTrue(TEXT("Without side thrust gravity returns to launch"),Box.Settled() && Box.TileHere()==Box.Floor()->StartTile);
        Box.Restart(); Tick(125);
    }
    if (FloorName==TEXT("28_Vertical") && Box.Floor()->bHard)
    {
        Fit(4,TEXT("西"));
        Box.Fire(4); Tick(170);
        Test.TestTrue(TEXT("Start is off the magnetic lane"),Box.TileHere()==Box.Floor()->StartTile);
        Box.Restart(); Tick(125);
    }
    if (FloorName==TEXT("29_Vertical") && Box.Floor()->bHard)
    {
        Fit(0,TEXT("下"));
        Fit(4,TEXT("东"));
        Box.Fire(4); Tick(200);
        Test.TestTrue(TEXT("Ground pull catches the low decoy"),Box.TileHere()==Box.Floor()->At({2,0},0));
        Box.Fire(0); Tick(84); Box.Fire(4); Tick(180);
        Test.TestTrue(TEXT("Adjacent upper anchor cannot rescue the low route"),Box.TileHere()==Box.Floor()->At({2,0},0));
        Box.Restart(); Tick(125);
    }
    if (FloorName==TEXT("30_Vertical"))
    {
        const int32 Face=Fit(1,TEXT("东"));
        for (int Turn=0;Turn<4;++Turn)
            if (Box.RollerHeading(Face,Turn)==TEXT("上")) Box.AlignRoller(1,Turn);
        Box.Fire(1); Tick(40);
        Test.TestTrue(TEXT("Suspended wall cannot be gripped from ground"),Box.Settled() && Box.TileHere()==Box.Floor()->StartTile);
        Box.Restart(); Tick(125);
    }
    FIntPoint Position=APBRoom::Grid(Box.GetActorLocation());
    for (const auto& Value:Actions)
    {
        const FString Action=Value->AsString();
        const TCHAR Op=Action[0];
        // Timed airborne inputs share the same 120 Hz simulation as the flat campaign.
        if (Op=='m' || Op=='r')
        {
            auto Side=[](TCHAR C) -> const TCHAR* {
                switch (C) {
                case 'E': return TEXT("东"); case 'S': return TEXT("南");
                case 'W': return TEXT("西"); case 'N': return TEXT("北");
                case 'U': return TEXT("上"); default: return TEXT("下");
                }
            };
            const int32 Id=Action[1]-'0',Face=Fit(Id,Side(Action[2]));
            if (Op=='r')
                for (int32 Turn=0;Turn<4;++Turn)
                    if (Box.RollerHeading(Face,Turn)==Side(Action[3])) Box.AlignRoller(Id,Turn);
            continue;
        }
        if (Op=='f') { Box.Fire(Action[1]-'0'); continue; }
        if (Op=='t') { Tick(FCString::Atoi(*Action.Mid(1))); continue; }
        if (Action.StartsWith(TEXT("at")))
        {
            TArray<FString> XYZ;
            Action.Mid(2).ParseIntoArray(XYZ,TEXT(","));
            const FVector Target(100.*FCString::Atoi(*XYZ[0]),100.*FCString::Atoi(*XYZ[1]),100.*FCString::Atoi(*XYZ[2]));
            const auto* Tile=Box.TileHere();
            if (!Test.TestTrue(FString::Printf(TEXT("%s expected %s, box %s"),*Box.Floor()->FloorId.ToString(),*Action,
                *Box.GetActorLocation().ToString()),Tile && Box.Settled() && Tile->GetActorLocation().Equals(Target,.1))) return false;
            continue;
        }
        const bool Transfer=Action==TEXT("Coast6") || Action==TEXT("Coast7");
        const bool IceRun=Action==TEXT("Rush4");
        const int32 H=Transfer || IceRun ? 0 : Action.Len()>1 ? Action[1]-'0' : 0;
        if (Op=='T') { Fit(0,TEXT("上")); continue; }
        if (Op=='F') { Fit(0,Names[(H+2)%4]); continue; }
        if (Op=='A') { Fit(4,Names[H]); continue; }
        if (Op=='V') { Fit(3,Names[H]); continue; }
        if (Op=='U') { Fit(3,TEXT("上")); continue; }
        if (Op=='N') { Fit(2,Names[H]); continue; }
        if (Op=='G') { Fit(2,TEXT("下")); continue; }
        if (Op=='L' || (Op=='R' && !IceRun && Box.CanRefit()))
        {
            const int32 Face=Fit(1,TEXT("下"));
            for (int32 Turns=0;Turns<4;++Turns)
                if (Box.RollerHeading(Face,Turns)==Names[H]) Box.AlignRoller(1,Turns);
            if (Op=='L') continue;
        }
        if (Op=='Y')
        {
            Box.Fire(2); Tick(35);
            const FVector Before=Box.FaceNormal(0);
            Box.Fire(2); Tick(35);
            Test.TestTrue(TEXT("Holding at one socket grants only one turn"),Box.FaceNormal(0).Equals(Before,.01));
            continue;
        }
        int32 Distance=1;
        if (Transfer || IceRun)
        {
            Box.Fire(0);
            Tick(IceRun ? 100 : Action==TEXT("Coast6") ? 150 : 108);
            Box.Fire(0); Tick(520);
            Distance=IceRun ? 4 : Action==TEXT("Coast6") ? 6 : 7;
            Test.TestTrue(TEXT("Settled at transfer or runway receiver"),Box.Settled());
        }
        else if (Op=='Q' || Op=='Z' || Op=='W')
        {
            Box.Fire(Op=='Q' ? 4 : 0); Tick(320);
            Distance=Op=='Q' ? 4 : Op=='Z' ? 2 : 3;
        }
        else if (Op=='K' || Op=='D')
        {
            Box.Fire(0); Tick(Op=='K' ? 290 : 108);
            Box.Fire(0);
            bool Returned=false;
            for (int32 T=0;T<290;++T)
            {
                Tick(1);
                Returned |= Box.Phase()==EPBPhase::Return;
            }
            Test.TestEqual(TEXT("Only the braking route rebounds"),Returned,Op=='K');
            Distance=Op=='K' ? 3 : 4;
            Test.TestTrue(TEXT("Settled after ice approach"),Box.Settled());
        }
        else if (Op=='I' || Op=='B')
        {
            Box.Fire(0); Tick(Op=='B' ? 108 : 290);
            Box.Fire(0); Tick(290);
            if (Op=='B') { Box.Fire(0); Tick(165); }
            Distance=Op=='B' ? 6 : 4;
        }
        else
        {
            Box.Fire(Op=='J' ? 3 : Op=='R' ? 1 : 0);
            Tick(165);
            Distance=Op=='J' ? 2 : 1;
        }
        Position+=Vectors[H]*Distance;
        if (!Test.TestEqual(FString::Printf(TEXT("Floor %s input %s"),*Box.Floor()->FloorId.ToString(),*Action),
                            APBRoom::Grid(Box.GetActorLocation()),Position)) return false;
        if (Box.Floor()->ExitUnlocked() && Position==APBRoom::Grid(Box.Floor()->ExitTile->GetActorLocation())) break;
    }
    Tick(450);
    return Test.TestTrue(FString::Printf(TEXT("%s completes traversal at %s"),*Box.Floor()->FloorId.ToString(),*Box.GetActorLocation().ToString()),Box.Phase()==EPBPhase::Complete);
}
}
#endif
