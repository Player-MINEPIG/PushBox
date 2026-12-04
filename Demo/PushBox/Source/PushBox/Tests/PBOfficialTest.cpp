#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Tests/AutomationEditorCommon.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/EditableTextBox.h"
#include "Player/PBBox.h"
#include "Game/PBGameMode.h"
#include "Tests/PBWidgetTest.h"
#include "UnrealClient.h"

class FOfficialJourney : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    const FString File=FPaths::ProjectSavedDir()/(FGuid::NewGuid().ToString()+TEXT(".json"));
    int32 Step=0;
    double Next=FPlatformTime::Seconds()+1.,Deadline=Next+45.;
    FName Original;
public:
    explicit FOfficialJourney(FAutomationTestBase& T):Test(T) {}
    ~FOfficialJourney() override { IFileManager::Get().Delete(*File); }

    bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if (Now>Deadline) { Test.AddError(FString::Printf(TEXT("Launch on Title, stalled at %d"),Step)); return true; }
        if (Now<Next) return false;
        for (const auto& Context:GEngine->GetWorldContexts())
        {
            auto* World=Context.World();
            if (!World || World->WorldType!=EWorldType::PIE) continue;
            auto* PC=World->GetFirstPlayerController();
            auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
            auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
            if (!Box || !HUD) continue;
            if (Step==12)
            {
                if (!Box->Floor() || !Box->Settled()) continue;
                Test.TestTrue(TEXT("PIE loads the moved official variant by its new ordinal"),
                    Box->Floor()->bCustomBoard && Box->Floor()->bHard &&
                    Box->Floor()->Title.ToString()==TEXT("03  Hard test") && !Box->Floor()->bIndependent);
                return true;
            }
            if (!Box->IsTitle()) continue;
            auto* S=World->GetGameInstance()->GetSubsystem<UPBBoards>();
            if (Step==0)
            {
                S->TestManifest=File;
                if (!Test.TestTrue(TEXT("Create temporary manifest"),FFileHelper::SaveStringToFile(TEXT("{\"version\":1,\"floors\":[]}"),*File))) return true;
                S->RuntimeCampaign=nullptr;
            }
            if (S->TestManifest!=File) { Test.AddError(TEXT("Missing isolated test manifest")); return true; }
            auto* Base=World->GetAuthGameMode<APBGameMode>()->ActiveCampaign.LoadSynchronous();
            auto* Campaign=S->CampaignFor(Base);
            auto& Floors=Campaign->Floors;
            int32 W,H;
            PC->GetViewportSize(W,H);
            const double Scale=FMath::Min(W/1220.,H/710.),L=W/Scale/2-440;
            auto Click=[&](double X,double Y){Test.TestTrue(TEXT("Official control"),HUD->Click({X*Scale,Y*Scale},*Box));};
            switch (Step)
            {
            case 0:
                Test.TestTrue(TEXT("PIE permits editing"),S->CanEditOfficial());
                Original=Floors[0].FloorId;
                Test.TestTrue(TEXT("Open editor"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Editor")));
                break;
            case 1: Click(W/Scale-126,566); break;
            case 2: FScreenshotRequest::RequestScreenshot(TEXT("OfficialPairs"),true,false); break;
            case 3: Click(L+740,99); break;
            case 4:
            {
                TArray<UUserWidget*> Pages;
                UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Pages,UUserWidget::StaticClass(),true);
                for (auto* Page:Pages)
                    if (auto* Field=Cast<UEditableTextBox>(Page->GetWidgetFromName(TEXT("Entry"))))
                        Field->OnTextCommitted.Broadcast(FText::FromString(TEXT("1")),ETextCommit::OnEnter);
                break;
            }
            case 5: Click(L+540,429); break;
            case 6:
                if (!Test.TestTrue(TEXT("Insert shifts pair and keeps both old variants"),Floors.Num()==Base->Floors.Num()+1 &&
                    Floors[1].FloorId==Original && Floors[1].Available[0] && Floors[1].Available[1] &&
                    Floors[0].Available[0] && !Floors[0].Available[1])) return true;
                Click(L+188,99); break;
            case 7: S->Draft.Title=TEXT("Hard test"); Click(L+640,201); break;
            case 8: Click(L+540,429); break;
            case 9:
                Test.TestTrue(TEXT("Grab first pair"),HUD->OfficialPointer({L+50,201},true,true));
                Test.TestTrue(TEXT("Drop at third row"),HUD->OfficialPointer({L+50,313},false,false));
                break;
            case 10: Click(L+540,429); break;
            case 11:
            {
                S->RuntimeCampaign=nullptr;
                auto& Reloaded=S->CampaignFor(Base)->Floors;
                FPBBoard Normal,Hard;
                Test.TestTrue(TEXT("Read back both variants in new position"),Reloaded.Num()==Base->Floors.Num()+1 &&
                    Reloaded[0].FloorId==Original && UPBBoards::ReadFloor(Reloaded[2],false,Normal) &&
                    UPBBoards::ReadFloor(Reloaded[2],true,Hard) && Normal.Title!=Hard.Title && Hard.Title==TEXT("Hard test"));
                FFileHelper::SaveStringToFile(TEXT("{}"),*File);
                Test.TestFalse(TEXT("Reject stale write"),S->WriteOfficial(0,1,false,true));
                UPBBoards::Travel(Box,S->RuntimeCampaign,2,true);
                break;
            }
            }
            ++Step;
            Next=Now+.4;
            return false;
        }
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBOfficialTest,"PushBox.Editor.Official",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FPBOfficialTest::RunTest(const FString&)
{
    if (!FApp::IsUnattended()) { AddError(TEXT("Run unattended to isolate campaign progress")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FOfficialJourney(*this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
