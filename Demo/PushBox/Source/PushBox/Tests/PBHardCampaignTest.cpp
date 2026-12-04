#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Tests/PBFlightReplay.h"

namespace
{
    class FHardFlight : public IAutomationLatentCommand
    {
    public:
        explicit FHardFlight(FAutomationTestBase& InTest) : Test(InTest) {}
        virtual bool Update() override
        {
            if (Plans.IsEmpty())
            {
                FString File;
                if (!FFileHelper::LoadFileToString(File,*(FPaths::ProjectDir()/TEXT("Design/Course.json"))) ||
                    !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(File),Plans) || Plans.IsEmpty())
                {
                    Test.AddError(TEXT("Missing hard-mode replay plans"));
                    return true;
                }
            }
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                auto* World=Context.World();
                auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
                auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
                if (!Box || !Box->Inventory() || !Box->Floor()->bHard) continue;
                if (Box->Floor()->FloorId!=Box->Floor()->Campaign->Floors[Stage].FloorId) continue;
                RunFloor(*Box);
                Deadline=FPlatformTime::Seconds()+35.;
                return Test.HasAnyErrors() || ++Stage==Plans.Num();
            }
            if (FPlatformTime::Seconds()<Deadline) return false;
            Test.AddError(FString::Printf(TEXT("Timed out waiting for hard floor %d"),Stage+1));
            return true;
        }
    private:
        void RunFloor(APBBox& Box)
        {
            auto Tick=[&](int32 Count){ for (int32 I=0;I<Count;++I) Box.Tick(1.f/120.f); };
            Tick(125);
            if (Stage==0)
            {
                auto* Progress=Box.GetGameInstance()->GetSubsystem<UPBInventory>();
                Test.TestTrue(TEXT("A locked hard successor stops automatic travel"),!Box.Floor()->HasNextFloor());
                Progress->ToggleAll();
                Test.TestEqual(TEXT("Hard replay covers directory"),Box.Floor()->Campaign->Floors.Num(),Plans.Num());
            }
            if (Stage==2 || Stage==5)
            {
                // Counterexamples: the normal launch timing or open gate loses the required stop.
                for (int32 Face=0;Face<6;++Face)
                    if (Box.FaceName(Face)==TEXT("西")) Box.Fit(0,Face);
                Box.Fire(0); Tick(Stage==2 ? 108 : 290);
                Box.Fire(0); Tick(420);
                if (Stage==2)
                    Test.TestFalse(TEXT("Ordinary boost docks on switch and shuts blue exit"),
                        Box.Floor()->CanEnter(Box.Floor()->At({7,0})));
                else
                    Test.TestTrue(TEXT("Open blue gate lets the ordinary approach slide past the beacon"),
                        APBRoom::Grid(Box.GetActorLocation()).X>4 && !Box.Floor()->ExitUnlocked());
                Box.Restart(); Tick(150);
            }
            if (Box.Floor()->bSealGyro && Stage>=4)
            {
                for (int32 F=0;F<6;++F) if (Box.FaceName(F)==TEXT("下")) Box.Fit(2,F);
                const FVector Before=Box.FaceNormal(0);
                Box.Fire(2); Tick(40);
                Test.TestTrue(TEXT("Sealed gyro cannot change orientation"),Box.FaceNormal(0).Equals(Before,.01));
            }
            if (!PBFlightReplay::Fly(Test,Box,Plans[Stage]->AsObject()->GetObjectField(TEXT("hard"))->GetArrayField(TEXT("actions")))) return;
            Test.TestTrue(TEXT("Hard completion recorded separately"),Box.Inventory()->Cleared(Box.Floor()->FloorId,true) &&
                !Box.Inventory()->Cleared(Box.Floor()->FloorId,false));
            Test.TestTrue(TEXT("Completion waits for choice"),Box.Phase()==EPBPhase::Complete);
            if (Stage==0)
            {
                auto* Progress=Box.GetGameInstance()->GetSubsystem<UPBInventory>();
                Progress->ToggleAll();
                Test.TestFalse(TEXT("Locked successor rejects input"),Box.Depart(1,true,true));
                Progress->ToggleAll();
            }
            Test.TestEqual(TEXT("Hard campaign ends at final pair"),!Box.Floor()->HasNextFloor(),Stage==Plans.Num()-1);
            if (Stage+1<Plans.Num())
            {
                Test.TestTrue(TEXT("Choose next hard"),Box.Depart(Box.Destination(true),true,true));
                Tick(120);
            }
        }
        FAutomationTestBase& Test;
        TArray<TSharedPtr<FJsonValue>> Plans;
        int32 Stage=0;
        double Deadline=FPlatformTime::Seconds()+35.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBHardCampaignTest,"PushBox.Game.HardCampaign",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPBHardCampaignTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FHardFlight(*this));
    return true;
}
#endif
