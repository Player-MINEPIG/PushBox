#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Tests/PBFlightReplay.h"
#include "UI/PBHUD.h"
#include "UnrealClient.h"

namespace
{
class FFinishJourney : public IAutomationLatentCommand
{
public:
    explicit FFinishJourney(FAutomationTestBase& InTest):Test(InTest) {}
    bool Update() override
    {
        if (FPlatformTime::Seconds()>Deadline)
        {
            Test.AddError(FString::Printf(TEXT("Finish journey stalled at %d"),Step));
            return true;
        }
        for (const auto& Context:GEngine->GetWorldContexts())
        {
            auto* World=Context.World();
            auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
            auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
            auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
            if (!Box || !HUD || !Box->Inventory()) continue;
            int32 W,H;
            PC->GetViewportSize(W,H);
            const double Scale=FMath::Min(W/1220.,H/710.);
            auto Click=[&](double X){ HUD->Click({W*.5+X*Scale,H*.5+96*Scale},*Box); };
            if (Step==4 && !Box->Settled())
            {
                FVector2D Pixel;
                const bool Leaving=Box->Phase()==EPBPhase::RideOut;
                const FVector Edge=Box->GetActorLocation()+FVector(0,0,Leaving ? -80 : 80);
                if (PC->ProjectWorldLocationToScreen(Edge,Pixel))
                {
                    if (Leaving && Pixel.Y<0.) SawExit=true;
                    if (!Leaving && Pixel.Y>H) SawEntry=true;
                }
                return false;
            }
            switch (Step)
            {
            case 0:
                if (!Box->Settled()) return false;
                Box->Fit(0,0);
                Box->Fire(0);
                break;
            case 1:
                if (Box->Phase()!=EPBPhase::DropIn)
                {
                    FVector2D Pixel;
                    if (PC->ProjectWorldLocationToScreen(Box->GetActorLocation()+FVector(0,0,80),Pixel))
                        LastTop=Pixel.Y;
                    return false;
                }
                Test.TestTrue(TEXT("Last falling frame cleared bottom including mount"),LastTop>H);
                break;
            case 2:
            case 4:
            {
                if (!Box->Settled()) return false;
                if (Step==4)
                {
                    Test.TestTrue(TEXT("Old lift clears top"),SawExit);
                    Test.TestTrue(TEXT("New lift starts below bottom"),SawEntry);
                }
                Test.TestEqual(TEXT("Selected difficulty"),Box->Floor()->bHard,Step==4);
                FString File;
                TArray<TSharedPtr<FJsonValue>> Plans;
                if (!FFileHelper::LoadFileToString(File,*(FPaths::ProjectDir()/TEXT("Design/Course.json"))) ||
                    !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(File),Plans) || Plans.IsEmpty())
                {
                    Test.AddError(TEXT("Missing first pair"));
                    return true;
                }
                const auto Plan=Plans[0]->AsObject()->GetObjectField(Step==4 ? TEXT("hard") : TEXT("normal"));
                if (!PBFlightReplay::Fly(Test,*Box,Plan->GetArrayField(TEXT("actions")))) return true;
                break;
            }
            case 3:
                Click(-119);
                Test.TestTrue(TEXT("Hard button starts lift"),Box->Phase()==EPBPhase::RideOut);
                break;
            case 5:
                Click(119);
                Test.TestTrue(TEXT("Locked button leaves result open"),Box->Phase()==EPBPhase::Complete);
                if (FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview")))
                    FScreenshotRequest::RequestScreenshot(TEXT("HardFinish"),true,false);
                break;
            case 6:
                Click(-119);
                Test.TestTrue(TEXT("Return button starts lift"),Box->Phase()==EPBPhase::RideOut);
                break;
            case 7:
                if (!Box->Settled()) return false;
                Test.TestTrue(TEXT("Returns to last normal"),!Box->Floor()->bHard && Box->Floor()->FloorId==TEXT("01_Ignition"));
                return true;
            }
            ++Step;
            return Test.HasAnyErrors();
        }
        return false;
    }
private:
    FAutomationTestBase& Test;
    bool SawExit=false,SawEntry=false;
    int32 Step=0;
    double LastTop=0.,Deadline=FPlatformTime::Seconds()+45.;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBFinishTest,"PushBox.Game.Finish",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FPBFinishTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FFinishJourney(*this));
    return true;
}
#endif
