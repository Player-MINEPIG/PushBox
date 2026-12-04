#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Player/PBBox.h"
#include "Tests/PBWidgetTest.h"
#include "UnrealClient.h"

namespace
{
    // Run on any official floor. Normal 13 exercises both refits and overflow.
    class FReadGuide : public IAutomationLatentCommand
    {
    public:
        explicit FReadGuide(FAutomationTestBase& In):Test(In) {}
        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline) { Test.AddError(TEXT("Guide did not open")); return true; }
            if (FPlatformTime::Seconds()<Next) return false;
            for (const auto& Context:GEngine->GetWorldContexts())
            {
                auto* World=Context.World();
                auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
                auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
                auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
                if (!HUD || !Box || !Box->Settled()) continue;
                Next=FPlatformTime::Seconds()+.35;
                if (Step++==0) { HUD->Back(); return false; }
                if (Step==2) return !Test.TestTrue(TEXT("Open walkthrough"),PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Guide")));
                TArray<UUserWidget*> Pages;
                UWidgetBlueprintLibrary::GetAllWidgetsOfClass(HUD,Pages,UPBScreen::StaticClass(),true);
                bool Diagram=false,More=false;
                int32 Current=0,Total=0;
                for (auto* Page:Pages) if (Page->IsVisible())
                {
                    TArray<UWidget*> Widgets;
                    Page->WidgetTree->GetAllWidgets(Widgets);
                    for (auto* W:Widgets) if (auto* Text=Cast<UTextBlock>(W); Text && Text->IsVisible())
                    {
                        const FString S=Text->GetText().ToString();
                        Diagram|=S==TEXT("按罗盘装配");
                        More|=S==TEXT("下一页");
                        FString A,B;
                        if (S.Split(TEXT("  /  "),&A,&B)) { Current=FCString::Atoi(*A); Total=FCString::Atoi(*B); }
                    }
                }
                if (!Test.TestTrue(TEXT("Diagram and page number"),Diagram && Current==Expected && Total>=Current)) return true;
                if (Returning) { HUD->Back(); return true; }
                if (Captured!=Current && FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview")))
                {
                    Captured=Current;
                    FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Guide_%s_%d"),*Box->Floor()->FloorId.ToString(),Current),true,false);
                    return false;
                }
                if (!Test.TestTrue(TEXT("Next button only before last page"),More==(Current<Total))) return true;
                if (!More)
                {
                    if (Box->Floor()->FloorId==TEXT("13_Orbital") && !Box->Floor()->bHard)
                        Test.TestTrue(TEXT("Three refits plus continuation"),Total>=4);
                    Returning=true;
                    Expected=FMath::Max(1,Current-1);
                    HUD->Scroll(-1);
                }
                else
                {
                    int32 W,H;
                    PC->GetViewportSize(W,H);
                    const double Scale=FMath::Min(W/1220.,H/710.);
                    if (!Test.TestTrue(TEXT("Click next"),HUD->Click({W*.5+171*Scale,H*.5+266*Scale},*Box))) return true;
                    ++Expected;
                }
                return false;
            }
            return false;
        }
    private:
        FAutomationTestBase& Test;
        int32 Step=0,Expected=1,Captured=0;
        bool Returning=false;
        double Next=0,Deadline=FPlatformTime::Seconds()+45;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBGuideTest,"PushBox.Game.Guide",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPBGuideTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FReadGuide(*this));
    return true;
}
#endif
