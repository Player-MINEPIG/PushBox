#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/OutputDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/PBBox.h"
#include "UI/PBHUD.h"
#include "Tests/PBWidgetTest.h"
#include "UnrealClient.h"

namespace
{
    class FTitleJourney : public IAutomationLatentCommand
    {
    public:
        explicit FTitleJourney(FAutomationTestBase& InTest):Test(InTest) {}
        bool Update() override
        {
            const double Now=FPlatformTime::Seconds();
            if (Now>Deadline) { Test.AddError(TEXT("Timed out travelling between title and first room")); return true; }
            if (Now<Next) return false;
            for (const auto& Context:GEngine->GetWorldContexts())
            {
                auto* World=Context.World();
                auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
                auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
                auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
                if (!Box || !HUD) continue;
                int32 W,H;
                PC->GetViewportSize(W,H);
                const double S=FMath::Min(W/1220.,H/710.);
                if ((Step==1 || (Step==10 && Box->Settled())) && FParse::Param(FCommandLine::Get(),TEXT("VerifyGameAudio")))
                {
                    FStringOutputDevice Waves;
                    GEngine->Exec(World,TEXT("au.Debug.ListWaves"),Waves);
                    Test.TestTrue(TEXT("Original score is active on the mixer"),Waves.Contains(TEXT("/Game/PushBox/Audio/Drift")));
                }
                switch (Step)
                {
                case 0:
                    if (!Box->IsTitle()) return false;
                    InitialLocation=Box->GetActorLocation();
                    if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview"))) FScreenshotRequest::RequestScreenshot(TEXT("OrbitalTitle"),true,false);
                    break;
                case 1:
                    Test.TestFalse(TEXT("Title cube drifts"),Box->GetActorLocation().Equals(InitialLocation,.01));
                    HUD->Click(FVector2D(W*.13+100*S,H*.43+90*S),*Box);
                    break;
                case 2:
                    Test.TestTrue(TEXT("Play opens directory on title"),Box->IsTitle() && HUD->BlocksGameplay());
                    if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview"))) FScreenshotRequest::RequestScreenshot(TEXT("CourseSelection"),true,false);
                    HUD->Click(FVector2D(W*.5+208*S,H*.5-58*S),*Box);
                    break;
                case 3:
                    Test.TestTrue(TEXT("Locked normal cannot be entered"),Box->IsTitle());
                    HUD->Click(FVector2D(W-269*S,42*S),*Box);
                    break;
                case 4:
                    if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview"))) FScreenshotRequest::RequestScreenshot(TEXT("HardSelection"),true,false);
                    HUD->Click(FVector2D(W*.5-208*S,H*.5-116*S),*Box);
                    break;
                case 5:
                    Test.TestTrue(TEXT("First hard needs normal victory"),Box->IsTitle());
                    HUD->Click(FVector2D(W-453*S,42*S),*Box);
                    break;
                case 6:
                    Test.TestTrue(TEXT("Unlock all enabled"),Box->GetGameInstance()->GetSubsystem<UPBInventory>()->AllOpen());
                    HUD->Click(FVector2D(W-453*S,42*S),*Box);
                    break;
                case 7:
                    Test.TestFalse(TEXT("Restoring locks preserves real progress"),Box->GetGameInstance()->GetSubsystem<UPBInventory>()->AllOpen());
                    HUD->Click(FVector2D(80*S,42*S),*Box);
                    break;
                case 8:
                    Test.TestFalse(TEXT("Back returns to title"),HUD->BlocksGameplay());
                    HUD->Click(FVector2D(W*.13+100*S,H*.43+90*S),*Box);
                    break;
                case 9: HUD->Click(FVector2D(W*.5-208*S,H*.5-116*S),*Box); break;
                case 10:
                    if (!Box->Floor() || !Box->Settled()) return false;
                    Test.TestEqual(TEXT("Choosing the first room starts play"),Box->Floor()->FloorId,FName(TEXT("01_Ignition")));
                    if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview"))) FScreenshotRequest::RequestScreenshot(TEXT("VisibleRollerReward"),true,false);
                    break;
                case 11:
                {
                    Test.TestEqual(TEXT("Positive X is east"),Box->FaceName(0),FString(TEXT("东")));
                    Test.TestEqual(TEXT("Negative X is west"),Box->FaceName(1),FString(TEXT("西")));
                    Test.TestEqual(TEXT("Negative Y is north"),Box->FaceName(3),FString(TEXT("北")));
                    const FVector North=FRotator(-40,Box->CameraYaw(),0).UnrotateVector(APBBox::Normal(3));
                    Test.TestTrue(TEXT("North projects to upper left at startup"),North.Y<0 && North.Z>0);
                    HUD->OpenRefit();
                    break;
                }
                case 12:
                    if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview"))) FScreenshotRequest::RequestScreenshot(TEXT("RefitMap"),true,false);
                    break;
                case 13:
                    Test.TestTrue(TEXT("Click map preview"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Map")));
                    Test.TestTrue(TEXT("Map opens"),HUD->IsMapExpanded());
                    break;
                case 14:
                    if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview"))) FScreenshotRequest::RequestScreenshot(TEXT("ExpandedMap"),true,false);
                    break;
                case 15:
                    HUD->Back();
                    Test.TestTrue(TEXT("Back closes only map"),HUD->IsRefitting() && !HUD->IsMapExpanded());
                    HUD->Back();
                    break;
                case 16: if (HUD->IsRefitting()) return false; HUD->Back(); break;
                case 17: Test.TestTrue(TEXT("Return to title"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Title"))); break;
                case 18:
                    if (!Box->IsTitle()) return false;
                    return true;
                }
                ++Step;
                Next=Now+.65;
                return false;
            }
            return false;
        }
    private:
        FAutomationTestBase& Test;
        FVector InitialLocation;
        int32 Step=0;
        double Next=FPlatformTime::Seconds()+.65,Deadline=FPlatformTime::Seconds()+45.;
    };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBTitleTest,"PushBox.Game.Title",EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FPBTitleTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTitleJourney(*this));
    return true;
}
#endif
