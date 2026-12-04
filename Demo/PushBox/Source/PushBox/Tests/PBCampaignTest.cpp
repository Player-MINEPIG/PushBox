#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Player/PBBox.h"
#include "UI/PBHUD.h"
#include "Misc/FileHelper.h"
#include "Tests/PBFlightReplay.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    // Travel is asynchronous. Within each loaded room, drive the normal pawn tick
    // and input commands by simulated time so the cooldown window is reproducible.
    class FPlayCampaign : public IAutomationLatentCommand
    {
    public:
        explicit FPlayCampaign(FAutomationTestBase& InTest) : Test(InTest) {}
        virtual bool Update() override
        {
            APBBox* Box = nullptr;
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                UWorld* World = Context.World();
                if (!World || !World->IsGameWorld() || !World->GetFirstPlayerController()) continue;
                Box = Cast<APBBox>(World->GetFirstPlayerController()->GetPawn());
                if (Box) break;
            }
            const auto* Room=Box ? Box->Floor() : nullptr;
            const FName Expected=Room && Room->Campaign && Room->Campaign->Floors.IsValidIndex(Stage)
                ? Room->Campaign->Floors[Stage].FloorId : NAME_None;
            if (!Box || !Box->Inventory() || !Room || Expected.IsNone() || Room->FloorId != Expected)
            {
                if (FPlatformTime::Seconds() < Deadline) return false;
                Test.AddError(FString::Printf(TEXT("Timed out waiting for real game floor %s"),*Expected.ToString()));
                return true;
            }
            auto Advance = [Box](int32 Ticks) { for (int32 I=0; I<Ticks; ++I) Box->Tick(1.f/120.f); };
            auto At = [Box](double X,double Y) {
                return Box->GetActorLocation().Equals(FVector(X*100.,Y*100.,45.),.1) && Box->Settled();
            };
            auto FitWorld = [Box](int32 Id, const TCHAR* Face) {
                for (int32 I=0;I<6;++I)
                    if (Box->FaceName(I)==Face) { Box->Fit(Id,I); return; }
            };
            auto Mesh=[Box](const TCHAR* Name) { return CastChecked<UStaticMeshComponent>(Box->GetDefaultSubobjectByName(Name)); };
            Advance(120);
            Test.TestTrue(TEXT("Start platform offers refitting"),Box->CanRefit());
            if (!Room->bFixedKit) Test.TestEqual(TEXT("Cumulative rewards"),Box->Inventory()->Items().Num(),Stage<3 ? 1 : Stage<6 ? 2 : Stage<16 ? 3 : Stage<19 ? 4 : 5);
            if (Stage==0)
            {
                Test.TestEqual(TEXT("Starter requires manual fitting"),Box->Inventory()->Items()[0].Face,INDEX_NONE);
                Box->Fit(0,1);
                const auto& Library=Box->Floor()->Campaign->SurfaceLibrary;
                Test.TestEqual(TEXT("All saved terrain records are browsable"),Library.Num(),18);
                FString Json;
                if (!FFileHelper::LoadFileToString(Json,*(FPaths::ProjectDir()/TEXT("Design/Course.json"))) ||
                    !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Plans) || Plans.Num()!=Box->Floor()->Campaign->Floors.Num())
                {
                    Test.AddError(TEXT("Missing paired flight plans"));
                    return true;
                }
                for (const auto& Surface : Library)
                    Test.TestTrue(TEXT("Terrain records have a description"),Surface && !Surface->Description.IsEmpty());
                const auto* Thruster=GetDefault<UPBThruster>();
                const auto* Roller=GetDefault<UPBRoller>();
                Test.TestTrue(TEXT("Modules have distinct feature colors and mounted sprites"),
                    Thruster->Sprite && Roller->Sprite && Thruster->Style().Color!=Roller->Style().Color);
                auto* HUD=CastChecked<APBHUD>(Box->GetWorld()->GetFirstPlayerController()->GetHUD());
                HUD->Back();
                Test.TestTrue(TEXT("Menu captures gameplay controls"),HUD->BlocksGameplay());
                HUD->Back();
                HUD->OpenRefit();
                Advance(100);
                for (int32 F=0;F<6;++F)
                    Test.TestTrue(TEXT("Every mount including empty covers separates from its seat"),
                        FVector::Dist(Box->RefitSocket(F),Box->RefitPoint(APBBox::Normal(F)*45.))>1.);
                HUD->ChooseRefitFace(4);
                UStaticMesh* Cover=Mesh(TEXT("Socket4"))->GetStaticMesh();
                HUD->CycleRefit(1);
                Test.TestTrue(TEXT("Preview updates both sockets immediately, before committing"),
                    Mesh(TEXT("Socket4"))->GetStaticMesh()==Thruster->FaceMesh && Mesh(TEXT("Socket1"))->GetStaticMesh()==Cover &&
                    Box->Inventory()->OnFace(1)==0);
                HUD->Back();
                Test.TestTrue(TEXT("Cancel restores both socket meshes"),
                    Mesh(TEXT("Socket1"))->GetStaticMesh()==Thruster->FaceMesh && Mesh(TEXT("Socket4"))->GetStaticMesh()==Cover);
                Advance(60);
                Test.TestEqual(TEXT("Browsing then backing out preserves the mounted item"),Box->Inventory()->OnFace(1),0);
                HUD->ChooseRefitFace(5);
                HUD->CycleRefit(1);
                HUD->Click(FVector2D(-100,-100),*Box);
                Test.TestEqual(TEXT("Outside click fits the choice on an empty underside"),Box->Inventory()->OnFace(5),0);
                Advance(60);
                HUD->Back();
                Advance(90);
                Test.TestTrue(TEXT("Leaving refit restores world position, sockets and input"),
                    !HUD->BlocksGameplay() && At(0,0) && Box->RefitSocket(5).Equals(Box->GetActorLocation()+FVector(0,0,-45),.1));
                Box->FireDirection(EPBScreenSide::Down);
                Advance(80);
                Test.TestTrue(TEXT("Downward exhaust lifts one tile"),Box->GetActorLocation().Z>140.);
                Advance(150);
                Test.TestTrue(TEXT("Lands on start"),At(0,0));
                FitWorld(0,TEXT("东"));
                const int32 LeftFaces[]={1,3,0,2}, RightFaces[]={2,1,3,0};
                for (int32 Angle=0;Angle<4;++Angle)
                {
                    Test.TestEqual(TEXT("W addresses top"),Box->FaceForScreen(EPBScreenSide::Up),4);
                    Test.TestEqual(TEXT("S addresses underside"),Box->FaceForScreen(EPBScreenSide::Down),5);
                    Test.TestEqual(TEXT("A addresses visible left"),Box->FaceForScreen(EPBScreenSide::Left),LeftFaces[Angle]);
                    Test.TestEqual(TEXT("D addresses visible right"),Box->FaceForScreen(EPBScreenSide::Right),RightFaces[Angle]);
                    Box->TurnCamera(1);
                    Advance(120);
                }
                Box->TurnCamera(-1);
                Advance(120);
                Box->FireDirection(EPBScreenSide::Right);
                const double ReadyBefore=Box->Inventory()->Items()[0].ReadyAt;
                bool SawDropIn=false,PassedOldCutoff=false;
                for (int32 I=0; I<900; ++I)
                {
                    Advance(1);
                    PassedOldCutoff |= Box->GetActorLocation().Z < -310.;
                    SawDropIn |= Box->Phase()==EPBPhase::DropIn && Box->GetActorLocation().Z>200 && Box->GetActorLocation().Size2D()<1;
                }
                Test.TestTrue(TEXT("Fall continues beyond the former fixed cutoff"),PassedOldCutoff);
                Test.TestTrue(TEXT("Returns from overhead preserving fitted face and cooldown deadline"),
                    SawDropIn && At(0,0) && Box->FaceName(Box->Inventory()->Items()[0].Face)==TEXT("东") &&
                    ReadyBefore==Box->Inventory()->Items()[0].ReadyAt);
                FitWorld(0,TEXT("西"));
                Box->Fire(0);
                Box->Fire(0);
                auto* Case=CastChecked<UStaticMeshComponent>(Box->GetDefaultSubobjectByName(TEXT("Case")));
                float Ahead=0.f, Behind=0.f, SecondForward=0.f;
                for (int32 I=0; I<205; ++I)
                {
                    Advance(1);
                    if (!Box->Settled()) continue;
                    const auto& Data=Case->GetCustomPrimitiveData().Data;
                    if (Data.Num()<4) continue;
                    if (Behind < -1.f) SecondForward=FMath::Max(SecondForward,Data[0]);
                    Ahead=FMath::Max(Ahead,Data[0]);
                    Behind=FMath::Min(Behind,Data[0]);
                }
                Test.TestTrue(TEXT("Pinned base: crown overshoots then rebounds twice"),Ahead>5.f && Behind < -1.f && SecondForward>.8f);
                Test.TestTrue(TEXT("One cooldown impulse travels one cell"),At(1,0));
                const int32 OldFace=Box->Inventory()->Items()[0].Face;
                FitWorld(0,TEXT("北"));
                Test.TestEqual(TEXT("Refitting rejected away from station"),Box->Inventory()->Items()[0].Face,OldFace);
                Box->Fire(0);
                Advance(165);
                Test.TestEqual(TEXT("No early reward"),Box->Inventory()->Items().Num(),1);
                Advance(350);
            }
            if (Stage==3)
            {
                Test.TestEqual(TEXT("Previous lift delivered a loose roller"),Box->Inventory()->Items()[1].Face,INDEX_NONE);
                FitWorld(1,TEXT("东"));
                auto* HUD=CastChecked<APBHUD>(Box->GetWorld()->GetFirstPlayerController()->GetHUD());
                HUD->OpenRefit();
                Advance(100);
                HUD->ChooseRefitFace(1);
                HUD->CycleRefit(1);
                Test.TestTrue(TEXT("Armed swap previews housing, drum and displaced thruster before commit"),
                    Mesh(TEXT("Drum1"))->GetStaticMesh()==GetDefault<UPBRoller>()->DrumMesh && !Mesh(TEXT("Drum0"))->GetStaticMesh() &&
                    Mesh(TEXT("Socket0"))->GetStaticMesh()==GetDefault<UPBThruster>()->FaceMesh && Box->Inventory()->OnFace(1)==0);
                HUD->AcceptRefit();
                Test.TestTrue(TEXT("Replacing a fitted item swaps both physical inventory instances"),
                    Box->Inventory()->OnFace(1)==1 && Box->Inventory()->OnFace(0)==0);
                Advance(60);
                HUD->Back();
                Advance(90);
                auto* Drum=Mesh(TEXT("Drum1"));
                const FQuat Rest=Drum->GetRelativeRotation().Quaternion();
                Box->Fire(1);
                Advance(8);
                Test.TestTrue(TEXT("A side-mounted roller spins without floor contact"),
                    Drum->GetStaticMesh() && !Rest.Equals(Drum->GetRelativeRotation().Quaternion(),.01) && At(0,0) &&
                    Box->FaceName(1)==TEXT("西") && Box->Feedback().StartsWith(TEXT("滚筒空转")));
                Advance(100);
                const FQuat Stopped=Drum->GetRelativeRotation().Quaternion();
                Advance(40);
                Test.TestTrue(TEXT("Unloaded drum coasts to rest without tipping the box"),
                    Stopped.Equals(Drum->GetRelativeRotation().Quaternion(),.001) && At(0,0));
                Box->Restart();
                Advance(120);
                FitWorld(0,TEXT("西"));
                FitWorld(1,TEXT("下"));
                const int32 Mount=Box->Inventory()->Items()[1].Face;
                for (int32 T=0;T<4;++T)
                {
                    Box->AlignRoller(1,T);
                    if (Box->RollerHeading(Mount,T)==TEXT("南")) break;
                }
                Box->Fire(1);
                Advance(18);
                Test.TestTrue(TEXT("Roll starts over an empty neighbour"),Box->Phase()==EPBPhase::Roll);
                Advance(98);
                Test.TestTrue(TEXT("The box tips into the void and falls"),
                    !Box->TileHere() && Box->GetActorLocation().Y>99. && Box->GetActorLocation().Z<0.);
                Advance(900);
                Test.TestTrue(TEXT("Falling returns to the launch pad"),At(0,0));
                Box->Restart();
                Advance(125);
                FitWorld(0,TEXT("西"));
                FitWorld(1,TEXT("下"));
                for (int32 T=0;T<4;++T)
                    if (Box->RollerHeading(Mount,T)==TEXT("南")) Box->AlignRoller(1,T);
                Box->Fire(0);
                Advance(135);
                Test.TestTrue(TEXT("Approach the bend"),At(1,0));
                Box->Fire(0);
                Advance(135);
                Test.TestTrue(TEXT("Roller's axis change is needed at the corner"),At(2,0) && !Box->CanRefit());
                Box->Fire(1);
                Advance(70);
                Test.TestTrue(TEXT("Exit waits for a destination"),
                    Box->Phase()==EPBPhase::Complete && Box->Floor()->ExitTile->GetActorLocation().Z==0.);
                Advance(350);
            }
            if (Stage==1)
            {
                FitWorld(0,TEXT("西"));
                Box->Fire(0); Advance(290);
                Test.TestTrue(TEXT("Ice preserves speed for two cells"),At(2,0));
                Box->Fire(0); Advance(350);
            }
            if (Stage==2)
            {
                TArray<UStaticMeshComponent*> Parts;
                Box->Floor()->ExitTile->GetComponents(Parts);
                Test.TestTrue(TEXT("Third exit displays the actual loose roller"),Parts.ContainsByPredicate(
                    [](const UStaticMeshComponent* Part){return Part->GetStaticMesh()==GetDefault<UPBRoller>()->FaceMesh;}));
                Box->Fire(0);
                Advance(290);
                Box->Fire(0);
                Advance(260);
                Test.TestTrue(TEXT("Slow entry rebounds to previous cell"),At(3,0));
                Box->Restart();
                Advance(120);
                Test.TestEqual(TEXT("Restart never grants duplicate parts"),Box->Inventory()->Items().Num(),1);
                Box->Fire(0);
                Advance(108);
                Box->Fire(0);
                Advance(260);
                Test.TestTrue(TEXT("Momentum clears the speed bump"),At(5,0));
                Box->Fire(0);
                Advance(350);
                Test.TestFalse(TEXT("Momentum lift connects to the new campaign"),!Box->Floor()->HasNextFloor());
            }
            if (Stage>=4)
            {
                const TSharedPtr<FJsonObject> Plan=Plans[Stage]->AsObject();
                Test.TestEqual(TEXT("Replay matches floor"),int32(Plan->GetNumberField(TEXT("n"))),Stage+1);
                if (Stage==6 || Stage==16 || Stage==19)
                    Test.TestEqual(TEXT("Salvaged part arrives in storage"),Box->Inventory()->Items().Last().Face,INDEX_NONE);
                if (Stage==19)
                {
                    const auto* Magnet=GetDefault<UPBMagnet>();
                    Test.TestTrue(TEXT("Magnet has its own art"),Magnet->FaceMesh && Magnet->Sprite);
                    FitWorld(4,TEXT("西"));
                    Box->Fire(4); Advance(150);
                    Test.TestTrue(TEXT("No anchor behind the launch pad"),At(0,0));
                }
                if (Stage==9)
                {
                    Test.TestTrue(TEXT("Reference dock has a turn socket"),Box->Floor()->StartTile->bTurnSocket);
                    const FVector Before=Box->FaceNormal(0);
                    FitWorld(2,TEXT("上"));
                    Box->Fire(2); Advance(35);
                    Test.TestTrue(TEXT("Top-mounted rotor cannot grip the socket"),Box->FaceNormal(0).Equals(Before,.01));
                    FitWorld(2,TEXT("下"));
                    auto* Plate=Mesh(*FString::Printf(TEXT("Drum%d"),Box->Inventory()->Items()[2].Face));
                    const FQuat Contact=Plate->GetComponentQuat();
                    Box->Fire(2); Advance(14);
                    Test.TestTrue(TEXT("Shoe holds its world orientation against the deck"),
                        Box->Phase()==EPBPhase::Pivot && Plate->GetComponentQuat().Equals(Contact,.01));
                    Advance(35);
                    const FVector Turned=Box->FaceNormal(0);
                    Box->Fire(2); Advance(35);
                    Test.TestTrue(TEXT("Second pulse at launch socket is rejected"),Box->FaceNormal(0).Equals(Turned,.01));
                    FitWorld(0,TEXT("西"));
                    for (int I=0;I<6;++I) { Box->Fire(0); Advance(165); }
                    FitWorld(0,TEXT("东"));
                    for (int I=0;I<6;++I) { Box->Fire(0); Advance(165); }
                    Test.TestTrue(TEXT("Returned to original launch socket"),At(0,0));
                    Box->Fire(2); Advance(35);
                    Test.TestFalse(TEXT("Re-entered socket can rotate again"),Box->FaceNormal(0).Equals(Turned,.01));
                    Box->Restart(); Advance(125);
                }
                if (!Room->bFixedKit) FitWorld(0,TEXT("西"));
                if (Stage>=6 && !Room->bFixedKit) FitWorld(2,TEXT("下"));
                if (Stage==4)
                {
                    FitWorld(0,TEXT("上"));
                    FitWorld(1,TEXT("下"));
                    const int32 Face=Box->Inventory()->Items()[1].Face;
                    for (int32 T=0;T<4;++T)
                        if (Box->RollerHeading(Face,T)==TEXT("东")) Box->AlignRoller(1,T);
                    Box->Fire(1); Advance(165);
                    Test.TestTrue(TEXT("Roll out lights the blind alley"),At(1,0) && Box->Floor()->ExitUnlocked());
                    Box->Fire(0); Advance(165);
                    Test.TestTrue(TEXT("Former roof jet returns to workshop"),At(0,0));
                    Box->Restart(); Advance(125);
                }
                if (Stage==10)
                {
                    Box->Fire(0); Advance(290);
                    Box->Fire(0); Advance(290);
                    Test.TestTrue(TEXT("Waiting between pulses docks on switch and closes blue gate"),
                        At(3,2) && !Box->Floor()->CanEnter(Box->Floor()->At({4,2})));
                    Box->Restart(); Advance(125);
                }
                if (Stage==8)
                {
                    // Take the tempting east bridge first. Only the eastern star is lit.
                    for (int I=0;I<4;++I) { Box->Fire(0); Advance(165); }
                    Test.TestTrue(TEXT("One of two stars cannot unlock the exit"),
                        At(6,0) && !Box->Floor()->ExitUnlocked());
                    Test.TestFalse(TEXT("Spent bridge cuts off the western beacon"),
                        Box->Floor()->CanEnter(Box->Floor()->At({3,0})));
                    Box->Restart(); Advance(125);
                }
                if (Stage==9)
                {
                    Box->Fire(0); Advance(165);
                    Box->Fire(0); Advance(165);
                    Box->Fire(2); Advance(35);
                    Box->Fire(0); Advance(165);
                    Test.TestTrue(TEXT("Switching early closes the route to the blue beacon"),
                        At(2,1) && !Box->Floor()->CanEnter(Box->Floor()->At({3,0})) &&
                        Box->Floor()->CanEnter(Box->Floor()->At({2,2})));
                    Box->Restart(); Advance(125);
                }
                if (Stage==11)
                {
                    // Both bridges look open. Burning the southern one prevents the amber return.
                    for (int I=0;I<4;++I) { Box->Fire(0); Advance(165); }
                    Test.TestTrue(TEXT("Wrong bridge is reachable but spent"),
                        At(4,2) && !Box->Floor()->CanEnter(Box->Floor()->At({4,2})));
                    Box->Restart(); Advance(125);
                }
                if (Stage==12)
                {
                    for (int I=0;I<3;++I) { Box->Fire(0); Advance(165); }
                    Test.TestTrue(TEXT("First junction visit opens north and blocks the tempting exit"),
                        At(3,2) && Box->Floor()->CanEnter(Box->Floor()->At({3,3})) &&
                        !Box->Floor()->CanEnter(Box->Floor()->At({3,1})));
                    Box->Restart(); Advance(125);
                }
                if (Stage==14)
                {
                    Box->Fire(0); Advance(165);
                    Test.TestTrue(TEXT("Dark amber gate returns the pawn to its approach"),At(1,0));
                    FitWorld(0,TEXT("东"));
                    Box->Fire(0); Advance(165);
                    Test.TestTrue(TEXT("Pushing onto R+ preserves blue even after docking"),
                        At(0,0) && !Box->Floor()->CanEnter(Box->Floor()->At({2,0})));
                    Box->Restart(); Advance(125);
                }
                if (Stage==15)
                {
                    auto Prepare=[&]()
                    {
                        Box->Restart(); Advance(125);
                        FitWorld(0,TEXT("西"));
                        FitWorld(1,TEXT("下"));
                        const int32 Face=Box->Inventory()->Items()[1].Face;
                        for (int32 T=0;T<4;++T)
                            if (Box->RollerHeading(Face,T)==TEXT("南")) Box->AlignRoller(1,T);
                    };
                    int32 First[2]={999,999},Last[2]={-1,-1},Hits[2]={0,0};
                    for (int32 Delay=91;Delay<=210;++Delay)
                    {
                        Prepare();
                        Box->Fire(0); Advance(Delay); Box->Fire(0); Advance(520);
                        for (int32 Lane=0;Lane<2;++Lane)
                            if (At(6+Lane,0))
                            {
                                First[Lane]=FMath::Min(First[Lane],Delay);
                                Last[Lane]=Delay;
                                ++Hits[Lane];
                            }
                    }
                    for (int32 Lane=0;Lane<2;++Lane)
                    {
                        UE_LOG(LogTemp,Display,TEXT("Ice transfer %d: ticks %d through %d at 120 Hz, %d hits"),
                            6+Lane,First[Lane],Last[Lane],Hits[Lane]);
                        Test.TestTrue(TEXT("Continuous timing window"),Hits[Lane]>0 && Last[Lane]-First[Lane]+1==Hits[Lane]);
                    }
                    Prepare();
                    Box->Fire(0); Advance(108); Box->Fire(0); Advance(520);
                    Test.TestTrue(TEXT("Early pulse overshoots the useful transfer"),At(7,0));
                    Box->Fire(1); Advance(80); Box->Fire(0); Advance(230);
                    Test.TestTrue(TEXT("Short runway rebounds before boost is ready"),At(8,1));
                    Prepare();
                    Box->Fire(0); Advance(290); Box->Fire(0); Advance(520);
                    Test.TestTrue(TEXT("Late pulse leaves a gap beside the box"),At(5,0) && !Box->Floor()->At({5,1}));
                    Prepare();
                }
                if (!PBFlightReplay::Fly(Test,*Box,Plan->GetObjectField(TEXT("normal"))->GetArrayField(TEXT("actions")))) return true;
                Test.TestEqual(TEXT("Last pair ends travel"),!Box->Floor()->HasNextFloor(),Stage==Plans.Num()-1);
                UE_LOG(LogTemp,Display,TEXT("Verified orbital floor %d"),Stage+1);
            }
            const auto& Course=*Box->Floor()->Campaign;
            Test.TestTrue(TEXT("Normal victory opens the matching hard room"),Box->Inventory()->CanPlay(Course,Stage,true));
            if (Stage+1<Plans.Num())
            {
                Test.TestTrue(TEXT("Next normal opens"),Box->Inventory()->CanPlay(Course,Stage+1,false));
                Test.TestFalse(TEXT("Next hard stays locked"),Box->Inventory()->CanPlay(Course,Stage+1,true));
                Test.TestFalse(TEXT("Cannot skip a normal floor"),Box->Inventory()->CanPlay(Course,Stage+2,false));
            }
            Test.TestTrue(TEXT("Completion waits for choice"),Box->Phase()==EPBPhase::Complete);
            Test.TestEqual(TEXT("Paired hard destination"),Box->Destination(false),Stage);
            if (Stage+1<Plans.Num())
            {
                Test.TestTrue(TEXT("Choose next normal"),Box->Depart(Box->Destination(true),false,true));
                Advance(45);
                Test.TestTrue(TEXT("Exit rises after choice"),Box->Phase()==EPBPhase::RideOut && Box->GetActorLocation().Z>45.);
                Advance(75);
            }
            ++Stage;
            Deadline = FPlatformTime::Seconds()+35.;
            return Stage==Plans.Num() || Test.HasAnyErrors();
        }
    private:
        FAutomationTestBase& Test;
        int32 Stage=0;
        TArray<TSharedPtr<FJsonValue>> Plans;
        double Deadline=FPlatformTime::Seconds()+35.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBCampaignTest,"PushBox.Game.Campaign",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FPBCampaignTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPlayCampaign(*this));
    return true;
}
#endif

