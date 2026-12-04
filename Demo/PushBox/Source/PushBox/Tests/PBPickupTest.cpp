#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Player/PBBox.h"
#include "Tests/PBWidgetTest.h"
#include "UnrealClient.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"

class FPickupJourney : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    const FString File=UPBBoards::Folder()/(FGuid::NewGuid().ToString()+TEXT(".json"));
    int32 Step=0;
    double Next=FPlatformTime::Seconds()+.5, Deadline=Next+50.;
public:
    explicit FPickupJourney(FAutomationTestBase& T):Test(T) {}
    ~FPickupJourney() override { IFileManager::Get().Delete(*File); }

    bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if (Now>Deadline) { Test.AddError(FString::Printf(TEXT("Pickup stalled at %d"),Step)); return true; }
        if (Now<Next) return false;
        for (const auto& Context:GEngine->GetWorldContexts())
        {
            auto* World=Context.World();
            auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
            auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
            auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
            if (!Box || !HUD) continue;
            auto* GI=World->GetGameInstance();
            auto* S=GI->GetSubsystem<UPBBoards>();
            int32 W,H;
            PC->GetViewportSize(W,H);
            const double Scale=FMath::Min(W/1220.,H/710.);
            auto Click=[&](double X,double Y){Test.TestTrue(TEXT("Control"),HUD->Click({X*Scale,Y*Scale},*Box));};
            auto Key=[&](FKey K,bool Down){PC->InputKey(FInputKeyParams(K,Down ? IE_Pressed : IE_Released,Down ? 1. : 0.));};
            const FIntVector Middle(1,0,0);
            switch (Step)
            {
            case 0:
                Test.TestFalse(TEXT("Standalone cannot edit campaign"),S->CanEditOfficial());
                Test.TestTrue(TEXT("Open editor"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Editor")));
                break;
            case 1:
                S->File=File;
                S->Draft.Tiles[Middle].Surface=TEXT("/Game/PushBox/Surfaces/Workshop.Workshop");
                Click(W/Scale-125,141+78*S->Parts.IndexOfByKey(S->Draft.Modules[0].Type));
                HUD->PaintCell({1,0},false,true);
                Test.TestEqual(TEXT("Brush attaches module"),S->Draft.Tiles[Middle].Pickup,S->Draft.Modules[0].Type);
                Key(EKeys::LeftControl,true); Key(EKeys::Z,true);
                break;
            case 2:
                Test.TestTrue(TEXT("Undo preserves tile"),S->Draft.Tiles[Middle].Pickup.IsEmpty());
                Key(EKeys::Z,false);
                break;
            case 3: Key(EKeys::RightShift,true); Key(EKeys::Z,true); break;
            case 4:
                Key(EKeys::Z,false); Key(EKeys::RightShift,false); Key(EKeys::LeftControl,false);
                Test.TestFalse(TEXT("Ctrl Shift Z restores pickup"),S->Draft.Tiles[Middle].Pickup.IsEmpty());
                FScreenshotRequest::RequestScreenshot(TEXT("PickupBrush"),true,false);
                break;
            case 5: Click(W/Scale-126,657); break;
            case 6: Click(W/Scale/2+90,H/Scale/2+88); break;
            case 7: case 9:
                if (!Box->Floor() || !Box->Settled()) return false;
                Test.TestEqual(TEXT("Entry inventory restored"),Box->Inventory()->Items().Num(),1);
                Box->Fit(0,1); Box->Fire(0);
                break;
            case 8: case 10:
                if (!Box->Settled() || Box->Inventory()->Items().Num()!=2) return false;
                Test.TestTrue(TEXT("Can refit on workshop"),Box->CanRefit());
                if (Step==8) { Box->Restart(); break; }
                Box->Fit(1,1);
                Test.TestEqual(TEXT("New module mounted"),Box->Inventory()->OnFace(1),1);
                Box->Fire(1);
                break;
            case 11:
            {
                if (Box->Phase()!=EPBPhase::Complete) return false;
                FPBBoard B;
                Test.TestTrue(TEXT("Pickup solution reproduced and reloaded"),Box->PublishPhase()==EPBPublishPhase::Passed &&
                    B.Read(File) && B.Published() && B.Solution.ItemTypes.Num()==2 && B.Solution.Inputs.Last().Item==1);
                Test.TestTrue(TEXT("Independent play leaves campaign untouched"),GI->GetSubsystem<UPBInventory>()->Items().IsEmpty());
                // Exercise campaign settlement separately, using a transient inventory and room.
                auto* Room=World->SpawnActor<APBRoom>();
                Room->Campaign=NewObject<UPBCampaign>(Room);
                auto& Floors=Room->Campaign->Floors;
                Floors.SetNum(2);
                Floors[0].FloorId=TEXT("first");
                Floors[1].FloorId=TEXT("later");
                Room->FloorId=Floors[0].FloorId;
                Room->BoardInventory=Box->Floor()->BoardInventory;
                auto* Tile=Box->Floor()->At({1,0});
                auto* Stock=NewObject<UPBInventory>(GI);
                Stock->Arrive(*Room);
                Test.TestTrue(TEXT("Regular entry ignores target stock"),Stock->Items().IsEmpty());
                Stock->Pickup(*Tile); Stock->Pickup(*Tile);
                Test.TestEqual(TEXT("Only once"),Stock->Items().Num(),1);
                Stock->PrepareSelection(); Stock->Arrive(*Room);
                Test.TestTrue(TEXT("Abandoned pickup discarded"),Stock->Available(*Tile) && Stock->Items().IsEmpty());
                Stock->ToggleAll();
                Stock->Arrive(*Room);
                Test.TestTrue(TEXT("Open mode without skipping grants nothing"),Stock->Items().IsEmpty());
                Room->FloorId=Floors[1].FloorId;
                Stock->Arrive(*Room);
                Test.TestEqual(TEXT("Skipping supplies shortage"),Stock->Items().Num(),1);
                Stock->Pickup(*Tile);
                Stock->CollectExit(*Room);
                Stock->PrepareSelection(); Stock->Arrive(*Room);
                Test.TestTrue(TEXT("Earned retained, loan removed, no repeat"),Stock->Items().Num()==1 && !Stock->Available(*Tile));
                Tile->PickupId+=TEXT("-second");
                Stock->Pickup(*Tile); Stock->CollectExit(*Room);
                Stock->PrepareSelection(); Stock->Arrive(*Room);
                Test.TestEqual(TEXT("Never trim surplus"),Stock->Items().Num(),2);
                const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(File+TEXT(".ini"));
                FFileHelper::SaveStringToFile(TEXT("[Test]"),*Ini);
                GConfig->LoadFile(Ini);
                Stock->WriteProgress(Ini);
                GConfig->UnloadFile(Ini);
                GConfig->LoadFile(Ini);
                auto* Reloaded=NewObject<UPBInventory>(GI);
                Reloaded->ReadProgress(Ini);
                Test.TestTrue(TEXT("Disk retains duplicate types and claimed pickup"),Reloaded->Items().Num()==2 &&
                    !Reloaded->Available(*Tile) && Reloaded->Cleared(Room->FloorId,false));
                GConfig->UnloadFile(Ini);
                IFileManager::Get().Delete(*Ini);
                Room->Destroy();
                return true;
            }
            }
            ++Step;
            Next=Now+.24;
            return false;
        }
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBPickupTest,"PushBox.Game.Pickup",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FPBPickupTest::RunTest(const FString&)
{
    if (!FApp::IsUnattended()) { AddError(TEXT("Run with -Unattended on Title to isolate progress")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FPickupJourney(*this));
    return true;
}
#endif
