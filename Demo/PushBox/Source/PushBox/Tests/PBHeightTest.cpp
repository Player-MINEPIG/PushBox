#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/PBBox.h"
#include "UnrealClient.h"

namespace
{
class FHeightJourney : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    int32 Stage=0;
    double Deadline=FPlatformTime::Seconds()+35.;
public:
    explicit FHeightJourney(FAutomationTestBase& InTest):Test(InTest) {}
    bool Update() override
    {
        if (FPlatformTime::Seconds()>Deadline)
        {
            Test.AddError(TEXT("Launch Height on Game?PBIndex=29?PBHard=1"));
            return true;
        }
        for (const auto& Context:GEngine->GetWorldContexts())
        {
            auto* World=Context.World();
            auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
            auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
            if (!Box || !Box->Floor() || !Box->Settled() || !Box->Floor()->bHard ||
                Box->Floor()->FloorId!=TEXT("30_Vertical")) continue;
            if (Stage==0)
            {
                FScreenshotRequest::RequestScreenshot(TEXT("VerticalLaunch"),true,false);
                ++Stage;
                return false;
            }
            auto Tick=[&](int Count){ while (Count-- > 0) Box->Tick(1.f/120.f); };
            auto Mount=[&](int Id,const TCHAR* Side) -> int32
            {
                for (int Face=0;Face<6;++Face)
                    if (Box->FaceName(Face)==Side) { Box->Fit(Id,Face); return Face; }
                return INDEX_NONE;
            };
            // The same rig should catch two different anchors solely by changing timing.
            for (const int Delay:{48,90,104})
            {
                Box->Restart(); Tick(125);
                Mount(0,TEXT("下"));
                const int Face=Mount(1,TEXT("西"));
                Mount(2,TEXT("南"));
                for (int Turn=0;Turn<4;++Turn)
                    if (Box->RollerHeading(Face,Turn)==TEXT("上")) Box->AlignRoller(1,Turn);
                Box->Fire(0); Tick(96);
                Box->Fire(1); Tick(Delay);
                Box->Fire(2); Tick(190);
                const bool Low=Delay==48;
                Test.TestTrue(FString::Printf(TEXT("Magnetic capture after %d ticks"),Delay),
                    Box->Settled() && Box->TileHere()==Box->Floor()->At({0,Low ? 2 : 4},Low ? 2 : 3));
            }
            return true;
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBHeightTest,"PushBox.Game.Height",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FPBHeightTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FHeightJourney(*this));
    return true;
}
#endif
