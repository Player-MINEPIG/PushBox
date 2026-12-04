#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Player/PBBox.h"
#include "Tests/PBWidgetTest.h"
#include "UnrealClient.h"

namespace
{
class FPublishJourney : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    const FString File=UPBBoards::Folder()/(FGuid::NewGuid().ToString()+TEXT(".json"));
    const FString Edited=TEXT("从起点向东推进");
    int32 Step=0;
    double Next=FPlatformTime::Seconds()+.5, Deadline=Next+45.;
public:
    explicit FPublishJourney(FAutomationTestBase& T):Test(T) {}
    ~FPublishJourney() override { IFileManager::Get().Delete(*File); }

    bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if (Now>Deadline) { Test.AddError(FString::Printf(TEXT("Publish stalled at %d"),Step)); return true; }
        if (Now<Next) return false;
        for (const auto& Context:GEngine->GetWorldContexts())
        {
            auto* World=Context.World();
            auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
            auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
            auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
            if (!Box || !HUD) continue;
            auto* S=Box->GetGameInstance()->GetSubsystem<UPBBoards>();
            int32 W,H;
            PC->GetViewportSize(W,H);
            const double Scale=FMath::Min(W/1220.,H/710.);
            const double X=W/Scale*.5,Y=H/Scale*.5;
            auto Click=[&](double A,double B){ Test.TestTrue(TEXT("Publish control"),HUD->Click({A*Scale,B*Scale},*Box)); };
            auto Slot=[&](FName Name){ Test.TestTrue(Name.ToString(),PBWidgetTest::Click(*HUD,*Box,Name)); };
            auto Shot=[](const TCHAR* Name){ FScreenshotRequest::RequestScreenshot(Name,true,false); };
            switch (Step)
            {
            case 0: Slot(TEXT("Slot_Editor")); break;
            case 1:
                S->File=File;
                Click(2*X-126,657);
                break;
            case 2: Shot(TEXT("PublishPrompt")); break;
            case 3: Click(X-90,Y+88); break;
            case 4:
                Test.TestFalse(TEXT("Cancel creates no file"),FPaths::FileExists(File));
                Click(2*X-126,657);
                break;
            case 5: Click(X+90,Y+88); break;
            case 6:
                if (!Box->Floor() || !Box->Settled()) return false;
                Test.TestTrue(TEXT("Explicit recording"),Box->PublishPhase()==EPBPublishPhase::Recording);
                Box->Fit(0,1);
                Box->Fire(0);
                Box->Restart();
                break;
            case 7:
                if (!Box->Settled()) return false;
                Box->Fire(0);
                Box->Fit(0,1);
                Box->Fire(0);
                Box->Fire(0);
                break;
            case 8:
                if (!Box->Settled() || Box->CooldownLeft(0)>0) return false;
                Box->Fire(0);
                break;
            case 9:
            {
                if (Box->Phase()!=EPBPhase::Complete) return false;
                FPBBoard B;
                if (!Test.TestTrue(TEXT("Only verified win is saved"),Box->PublishPhase()==EPBPublishPhase::Passed &&
                    B.Read(File) && B.Published())) return true;
                Test.TestEqual(TEXT("Restart and rejected inputs omitted"),B.Solution.Inputs.Num(),3);
                const auto& G=B.Solution.Stages[0];
                Test.TestEqual(TEXT("West mount"),G.Faces[2],FString(TEXT("1")));
                Test.TestTrue(TEXT("Two eastward actions"),G.Steps.Num()==2 && G.Steps[0].Contains(TEXT("向东")));
                Shot(TEXT("PublishSuccess"));
                break;
            }
            case 10: Click(X,Y*1.04+22); break;
            case 11:
                if (!Box->IsTitle() || !HUD->BlocksGameplay()) return false;
                Shot(TEXT("PublishEditor"));
                break;
            case 12: Click(X-290,98); break;
            case 13: Shot(TEXT("PublishEdit")); break;
            case 14: Click(X-86,Y+103); break;
            case 15:
            {
                TArray<UUserWidget*> Pages;
                UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Pages,UUserWidget::StaticClass(),true);
                for (auto* Page:Pages)
                    if (auto* Field=Cast<UEditableTextBox>(Page->GetWidgetFromName(TEXT("Entry"))))
                        Field->OnTextCommitted.Broadcast(FText::FromString(Edited),ETextCommit::OnEnter);
                break;
            }
            case 16: Click(X+230,Y+103); break;
            case 17: Slot(TEXT("Slot_Save")); break;
            case 18:
            {
                FPBBoard B;
                if (!Test.TestTrue(TEXT("Edited guide survives reload"),B.Read(File) && B.Published() &&
                    B.Solution.Stages[0].Steps[0]==Edited)) return true;
                S->Edit(MoveTemp(B),File);
                Click(X+290,98);
                break;
            }
            case 19:
                if (Box->Phase()!=EPBPhase::Complete) return false;
                Test.TestTrue(TEXT("Disk replay survives prose edits"),Box->PublishPhase()==EPBPublishPhase::Passed);
                Click(X,Y*1.04+22);
                break;
            case 20:
                if (!Box->IsTitle() || !HUD->BlocksGameplay()) return false;
                HUD->PaintCell({1,1},false,true);
                Test.TestFalse(TEXT("Layout change invalidates publication"),S->Draft.Published());
                S->Undo(false);
                if (!Test.TestTrue(TEXT("Undo restores exact verified layout"),S->Draft.Published())) return true;
                Slot(TEXT("Slot_Play"));
                break;
            case 21:
                if (!Box->Floor() || !Box->Settled()) return false;
                Test.TestTrue(TEXT("Ordinary play does not record"),Box->PublishPhase()==EPBPublishPhase::None);
                HUD->Back();
                break;
            case 22: Slot(TEXT("Slot_Guide")); break;
            case 23:
            {
                TArray<UUserWidget*> Pages;
                UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Pages,UPBScreen::StaticClass(),true);
                bool Found=false;
                for (auto* Page:Pages)
                {
                    TArray<UWidget*> Widgets;
                    Page->WidgetTree->GetAllWidgets(Widgets);
                    for (auto* Widget:Widgets)
                        if (auto* Text=Cast<UTextBlock>(Widget))
                            Found|=Text->IsVisible() && Text->GetText().ToString()==Edited;
                }
                Test.TestTrue(TEXT("Player sees edited guide"),Found);
                Shot(TEXT("PublishedGuide"));
                break;
            }
            case 24: HUD->Back(); break;
            case 25: Click(X,Y+139); break;
            case 26:
                if (!Box->IsTitle() || !HUD->BlocksGameplay()) return false;
                S->Draft.Solution.Inputs[0].Value=0;
                Click(X+290,98);
                break;
            case 27:
                if (Box->Phase()!=EPBPhase::Complete) return false;
                Test.TestTrue(TEXT("Wrong direction cannot pass replay"),Box->PublishPhase()==EPBPublishPhase::Failed);
                {
                    FPBBoard B;
                    Test.TestTrue(TEXT("Failure leaves saved solution intact"),B.Read(File) && B.Published() &&
                        B.Solution.Inputs[0].Value==1);
                }
                Click(X,Y*1.04+22);
                break;
            case 28:
            {
                if (!Box->IsTitle() || !HUD->BlocksGameplay()) return false;
                FPBBoard B;
                if (!Test.TestTrue(TEXT("Load spatial fixture"),B.Read(UPBBoards::Official(TEXT("30_Vertical"),true)))) return true;
                S->Edit(MoveTemp(B),File);
                Click(2*X-126,657);
                break;
            }
            case 29: Click(X+90,Y+88); break;
            case 30:
            {
                if (!Box->Floor() || !Box->Settled()) return false;
                S->PlayRate=.5;
                auto Wait=[&](int Frames){ while (Frames-- > 0) Box->Tick(1.f/60.f); };
                Box->Fit(0,5);
                Box->Fit(1,0);
                Box->Fit(4,3);
                Box->Fit(3,4);
                for (int Turn=0;Turn<4;++Turn)
                    if (Box->RollerHeading(0,Turn)==TEXT("上")) Box->AlignRoller(1,Turn);
                Box->Fire(0); Wait(96);
                Box->Fire(1); Wait(42);
                Box->Fire(0); Wait(56);
                Box->Fire(4); Wait(200);
                Box->Fire(3); Wait(130);
                Box->Fire(0);
                S->PlayRate=1.;
                break;
            }
            case 31:
            {
                if (Box->Phase()!=EPBPhase::Complete) return false;
                FPBBoard B;
                if (!Test.TestTrue(TEXT("Timed wall roll replay publishes"),Box->PublishPhase()==EPBPublishPhase::Passed &&
                    B.Read(File) && B.Published())) return true;
                const auto& G=B.Solution.Stages[0];
                Test.TestTrue(TEXT("World arrow, half-speed interval and all six actions"),
                    G.Faces[0]==TEXT("2上") && G.Steps.Num()==6 && G.Steps[1].Contains(TEXT("1.60")));
                return true;
            }
            }
            ++Step;
            Next=Now+.45;
            Deadline=Now+30.;
            return false;
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBPublishTest,"PushBox.Game.Publish",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FPBPublishTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPublishJourney(*this));
    return true;
}
#endif
