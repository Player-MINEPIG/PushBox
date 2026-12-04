#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/PBBox.h"
#include "UnrealClient.h"
#include "UI/PBHUD.h"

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
                // This test jumps directly to the final hard board on a fresh profile.
                auto* Progress=World->GetGameInstance()->GetSubsystem<UPBInventory>();
                if (!Progress->AllOpen()) Progress->ToggleAll();
                Progress->Arrive(*Box->Floor());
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
            auto* HUD=CastChecked<APBHUD>(PC->GetHUD());
            int32 W,H;
            PC->GetViewportSize(W,H);
            const double Scale=FMath::Min(W/1220.,H/710.);
            auto ChangeRate=[&](double Expected)
            {
                Test.TestTrue(TEXT("Rate control accepts click"),HUD->Click({W-254*Scale,43*Scale},*Box));
                Test.TestEqual(TEXT("Selected simulation speed"),World->GetGameInstance()->GetSubsystem<UPBBoards>()->PlayRate,Expected);
            };
            // Compare the same half-second of motion and cooldown at three real durations.
            Mount(0,TEXT("下"));
            Box->Fire(0);
            Tick(60);
            const double Z=Box->GetActorLocation().Z,Remaining=Box->CooldownLeft(0);
            for (double Rate:{.5,2.})
            {
                Box->Restart(); Tick(260);
                Mount(0,TEXT("下"));
                Box->Fire(0);
                ChangeRate(Rate);
                Tick(int(60/Rate));
                Test.TestTrue(TEXT("Equal jump height and cooldown at equal simulation time"),
                    FMath::IsNearlyEqual(Box->GetActorLocation().Z,Z,.01) &&
                    FMath::IsNearlyEqual(Box->CooldownLeft(0),Remaining,.001));
            }
            ChangeRate(1.);
            // Waiting longer in the launch column never lines up with the upper anchor.
            for (bool Shift:{false,true})
            {
                Box->Restart(); Tick(125);
                Mount(0,TEXT("下"));
                const int Face=Mount(1,TEXT("东"));
                Mount(4,TEXT("北"));
                for (int Turn=0;Turn<4;++Turn)
                    if (Box->RollerHeading(Face,Turn)==TEXT("上")) Box->AlignRoller(1,Turn);
                Box->Fire(0); Tick(96);
                Box->Fire(1); Tick(42);
                if (Shift) Box->Fire(0);
                Tick(56);
                Box->Fire(4); Tick(220);
                if (Shift)
                    Test.TestTrue(TEXT("Lateral transfer catches the upper anchor"),
                        Box->Settled() && Box->TileHere()==Box->Floor()->At({1,-4},3));
                else
                    Test.TestTrue(TEXT("Vertical-only attempt misses the high lane"),Box->TileHere()==Box->Floor()->StartTile);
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
