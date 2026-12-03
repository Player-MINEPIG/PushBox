#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Player/PBBox.h"
#include "UI/PBHUD.h"
#include "Tests/PBWidgetTest.h"

namespace
{
    class FVisitTopFloor : public IAutomationLatentCommand
    {
    public:
        explicit FVisitTopFloor(FAutomationTestBase& InTest) : Test(InTest) {}
        virtual bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(TEXT("Timed out navigating the rendered floor directory"));
                return true;
            }
            if (Now < NextClick) return false;
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                auto* World = Context.World();
                if (!World || !World->IsGameWorld()) continue;
                auto* PC = World->GetFirstPlayerController();
                auto* Box = PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
                auto* HUD = PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
                if (!HUD || !Box || !Box->Inventory() || !Box->Settled()) continue;
                int32 W, H;
                PC->GetViewportSize(W,H);
                const double Scale = FMath::Min(W/1220.,H/710.);
                auto Click = [&](double X, double Y)
                {
                    return HUD->Click(FVector2D(W*.5+X*Scale,H*.5+Y*Scale),*Box);
                };
                auto ClickWorld=[&](FVector Position)
                {
                    FVector2D Pixel;
                    return PC->ProjectWorldLocationToScreen(Position,Pixel) && HUD->Click(Pixel,*Box);
                };
                if (Step==-18) HUD->Back();
                else if (Step==-17)
                {
                    Capture(TEXT("PauseWithoutGuide"));
                }
                else if (Step==-16) Test.TestTrue(TEXT("Open guide from pause menu"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Guide")));
                else if (Step==-15)
                {
                    Capture(TEXT("RequestedGuide"));
                }
                else if (Step==-14)
                {
                    HUD->Back();
                    Test.TestTrue(TEXT("Closing the guide returns to the paused menu"),HUD->BlocksGameplay());
                    HUD->Back();
                }
                else if (Step==-13)
                {
                    Box->Fit(0,1);
                    const double Ready=Box->Inventory()->Items()[0].ReadyAt;
                    ClickWorld(Box->GetActorLocation()+45.*Box->FaceNormal(1));
                    Test.TestTrue(TEXT("Click mounted thruster opens station"),HUD->IsRefitting());
                    Test.TestEqual(TEXT("Clicking its face does not fire the thruster"),Box->Inventory()->Items()[0].ReadyAt,Ready);
                }
                else if (Step==-12) HUD->Back();
                else if (Step==-11)
                {
                    if (HUD->BlocksGameplay()) return false;
                    Box->Fire(0);
                }
                else if (Step==-10)
                {
                    Test.TestFalse(TEXT("Stopped one square beyond the station"),Box->CanRefit());
                    ClickWorld(Box->GetActorLocation());
                    Test.TestFalse(TEXT("Clicking the box on ordinary ground keeps the board active"),HUD->BlocksGameplay());
                }
                else if (Step==-9)
                {
                    HUD->OpenRefit();
                    Test.TestFalse(TEXT("Refit requires a workshop or start"),HUD->IsRefitting());
                }
                else if (Step==-8)
                {
                    if (HUD->BlocksGameplay()) return false;
                    Box->Restart();
                }
                else if (Step==-7) Test.TestTrue(TEXT("Restart restores the station"),Box->CanRefit());
                else if (Step==-6)
                {
                    Test.TestTrue(TEXT("Click visible exit tile"),ClickWorld(Box->Floor()->ExitTile->GetActorLocation()));
                    const auto* Page=HUD->ViewedTile();
                    Test.TestTrue(TEXT("Click selects the exit instead of the tile under the pawn"),
                        Page && *Page==FPBTileEntry::From(*Box->Floor()->ExitTile));
                }
                else if (Step==-5) HUD->Back();
                else if (Step==-4) { if (HUD->BlocksGameplay()) return false; }
                else if (Step==-3)
                {
                    OriginalYaw=Box->CameraYaw();
                    HUD->Click(FVector2D(80*Scale,H-33*Scale),*Box);
                }
                else if (Step==-2)
                {
                    Test.TestTrue(TEXT("Q control orbits positive"),Box->CameraYaw()-OriginalYaw>70);
                    HUD->Click(FVector2D(W-80*Scale,H-33*Scale),*Box);
                }
                else if (Step==-1) Test.TestTrue(TEXT("E control reverses the orbit"),FMath::Abs(Box->CameraYaw()-OriginalYaw)<12.);
                else if (Step==0) HUD->Back();
                else if (Step==1) Test.TestTrue(TEXT("Open floor directory"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Floors")));
                else if (Step==2) HUD->Click(FVector2D(W-453*Scale,42*Scale),*Box);
                else if (Step>=3 && Step<=6) Click(339,195);
                else if (Step<11) NextClick=Now;
                else if (Step==11) Capture(TEXT("OrbitalDirectory"));
                else if (Step==12) Click(208,65);
                else if (Step==13)
                {
                    if (Box->Floor()->FloorId!=TEXT("24_Orbital")) return false;
                    Test.TestEqual(TEXT("Direct entry restores all available parts"),Box->Inventory()->Items().Num(),5);
                    Test.TestFalse(TEXT("Beacon inspections start incomplete"),Box->Floor()->AllTargetsLit());
                    Capture(TEXT("OrbitalFloor24"));
                }
                else if (Step==14) HUD->Back();
                else if (Step==15) Click(0,140);
                else if (Step==16 && !Box->Floor()->bHard) { Click(208,65); return false; }
                else if (Step==16)
                {
                    if (!Box->Floor()->bHard || Box->Floor()->FloorId!=TEXT("24_Orbital")) return false;
                    Capture(TEXT("OrbitalHardFloor24"));
                    Test.TestEqual(TEXT("Hard direct entry reconstructs unmounted inventory"),
                        Box->Inventory()->Items()[3].Face,INDEX_NONE);
                }
                else if (Step==17)
                {
                    Test.TestTrue(TEXT("Click cube on board"),ClickWorld(Box->GetActorLocation()));
                    Test.TestTrue(TEXT("Cube opens refit"),HUD->IsRefitting());
                }
                else if (Step==18)
                {
                    HUD->ChooseRefitFace(5);
                    HUD->CycleRefit(2);
                }
                else if (Step==19) HUD->Click(FVector2D(W*.5+142*Scale,H-210*Scale),*Box);
                else if (Step==20) Capture(TEXT("RollerArrowRefit"));
                else if (Step==21) HUD->AcceptRefit();
                else if (Step==22)
                {
                    Test.TestEqual(TEXT("Hand fitting puts the roller underneath"),Box->Inventory()->Items()[1].Face,5);
                    Test.TestEqual(TEXT("Visible mount control rotates the installed axle"),Box->Inventory()->Items()[1].MountTurns,1);
                    HUD->ChooseRefitFace(5);
                    HUD->CycleRefit(1);
                }
                else if (Step==23) Capture(TEXT("GyroContactFace"));
                else if (Step==24) HUD->AcceptRefit();
                else if (Step==25)
                {
                    Test.TestEqual(TEXT("Gyro selected on underside"),Box->Inventory()->Items()[2].Face,5);
                    const auto* Gyro=GetDefault<UPBGyro>();
                    for (const UStaticMesh* Mesh:{Gyro->FaceMesh.Get(),Gyro->HousingMesh.Get(),Gyro->DrumMesh.Get()})
                        for (const auto& Slot:Mesh->GetStaticMaterials())
                            Test.TestTrue(TEXT("Cooked gyro material matches its authored slot"),Slot.MaterialInterface &&
                                Slot.MaterialInterface->GetName()==TEXT("MI_")+Slot.MaterialSlotName.ToString());
                    Capture(TEXT("GyroRefitOverview"));
                }
                else if (Step==26) HUD->Back();
                else if (Step==27)
                {
                    if (HUD->BlocksGameplay()) return false;
                    bool bSelected=false;
                    for (TActorIterator<APBTile> It(World); It; ++It)
                    {
                        if (!It->bTurnSocket || *It==Box->TileHere()) continue;
                        FVector2D Pixel;
                        if (!PC->ProjectWorldLocationToScreen(It->GetActorLocation(),Pixel) ||
                            Pixel.X<W*.20 || Pixel.X>W*.80 || Pixel.Y<H*.16 || Pixel.Y>H*.83) continue;
                        if (!ClickWorld(It->GetActorLocation())) continue;
                        const auto* Page=HUD->ViewedTile();
                        bSelected=Page && *Page==FPBTileEntry::From(**It);
                        break;
                    }
                    Test.TestTrue(TEXT("World click selects the socket and its underlying terrain"),bSelected);
                }
                else if (Step==28)
                {
                    Capture(TEXT("SocketArchive"));
                }
                else if (Step==29) HUD->Back();
                else if (Step==30)
                {
                    if (HUD->BlocksGameplay()) return false;
                    Box->Fit(0,0);
                    Box->Fit(3,2);
                }
                else if (Step==31) Capture(TEXT("CompassMounts"));
                else if (Step==32) Box->TurnCamera(1);
                else if (Step==33) Capture(TEXT("CompassRotated"));
                else return true;
                ++Step;
                NextClick=Now+(Step==18 || Step==28 ? 1.2 : .6);
                return false;
            }
            return false;
        }
    private:
        static void Capture(const TCHAR* Name)
        {
            if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview")))
                FScreenshotRequest::RequestScreenshot(Name,true,false);
        }
        FAutomationTestBase& Test;
        int32 Step = -18;
        double OriginalYaw=0.;
        double Deadline=FPlatformTime::Seconds()+75., NextClick=0.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBDirectoryTest,"PushBox.Game.Directory",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)

bool FPBDirectoryTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FVisitTopFloor(*this));
    return true;
}
#endif
