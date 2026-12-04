#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Player/PBBox.h"
#include "Tests/PBWidgetTest.h"
#include "UnrealClient.h"

namespace
{
    // Start on Game without travel options. Wait for the visible instruction before acting
    // so that a stale hint or a cancelled selection cannot pass the walkthrough.
    class FIntroJourney : public IAutomationLatentCommand
    {
    public:
        explicit FIntroJourney(FAutomationTestBase& InTest):Test(InTest) {}
        bool Update() override
        {
            const double Now=FPlatformTime::Seconds();
            if (Now>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Intro stalled at action %d"),Step));
                return true;
            }
            if (Now<Next) return false;
            for (const auto& Context:GEngine->GetWorldContexts())
            {
                auto* World=Context.World();
                auto* PC=World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
                auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
                auto* HUD=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
                if (!Box || !HUD || !Box->Floor()) continue;
                if (Step==17) return Box->Floor()->FloorId==TEXT("02_Reorient");
                TArray<UUserWidget*> Pages;
                UWidgetBlueprintLibrary::GetAllWidgetsOfClass(HUD,Pages,UPBScreen::StaticClass(),true);
                auto Shows=[&](const TCHAR* Part)
                {
                    for (auto* Page:Pages)
                    {
                        if (!Page->IsVisible()) continue;
                        TArray<UWidget*> Widgets;
                        Page->WidgetTree->GetAllWidgets(Widgets);
                        for (auto* Widget:Widgets)
                            if (auto* Text=Cast<UTextBlock>(Widget))
                                if (Text->IsVisible() && Text->GetText().ToString().Contains(Part))
                                {
                                    if (Captured!=Step && FParse::Param(FCommandLine::Get(),TEXT("CampaignPreview")))
                                    {
                                        Captured=Step;
                                        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Intro%02d"),Step),true,false);
                                        Next=Now+.15;
                                        return false;
                                    }
                                    return true;
                                }
                    }
                    return false;
                };
                int32 W,H;
                PC->GetViewportSize(W,H);
                const double S=FMath::Min(W/1220.,H/710.);
                switch (Step)
                {
                case 0:
                {
                    if (!Shows(TEXT("点击电梯")) || !Box->Settled()) return false;
                    FVector2D Pixel;
                    if (!PC->ProjectWorldLocationToScreen(Box->Floor()->ExitTile->GetActorLocation(),Pixel)) return false;
                    HUD->Click(Pixel,*Box);
                    break;
                }
                case 1:
                    if (!Shows(TEXT("已查看终点"))) return false;
                    HUD->Back();
                    break;
                case 2:
                    if (!Shows(TEXT("点击右上角"))) return false;
                    HUD->Click({W-90*S,43*S},*Box);
                    break;
                case 3:
                    if (!Shows(TEXT("点击上方的组件"))) return false;
                    PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Modules"));
                    break;
                case 4:
                    if (!Shows(TEXT("查看另一件组件"))) return false;
                    HUD->Scroll(1);
                    break;
                case 5:
                    if (!Shows(TEXT("已学会浏览"))) return false;
                    HUD->Back();
                    break;
                case 6:
                    if (!Shows(TEXT("点击「改装组件」"))) return false;
                    PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Refit"));
                    break;
                case 7:
                    if (!Shows(TEXT("点击西面"))) return false;
                    HUD->ChooseRefitFace(1);
                    break;
                case 8:
                    if (!Shows(TEXT("点击推进器"))) return false;
                    HUD->CycleRefit(1);
                    break;
                case 9:
                    if (!Shows(TEXT("确认安装"))) return false;
                    HUD->Back();
                    break;
                case 10:
                    if (!Shows(TEXT("点击西面"))) return false;
                    Test.TestEqual(TEXT("Cancelled preview stays unmounted"),Box->Inventory()->OnFace(1),INDEX_NONE);
                    HUD->ChooseRefitFace(1);
                    break;
                case 11: HUD->CycleRefit(1); break;
                case 12: HUD->AcceptRefit(); break;
                case 13:
                    if (!Shows(TEXT("推进器已装好"))) return false;
                    PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_Done"));
                    break;
                case 14:
                    if (!NumberKeyDown)
                    {
                        if (!Shows(TEXT("按 A 或点击"))) return false;
                        BeforeNumberKey=Box->GetActorLocation();
                        PC->InputKey(FInputKeyParams(EKeys::One,IE_Pressed,1.));
                        NumberKeyDown=true;
                        Next=Now+.85;
                        return false;
                    }
                    PC->InputKey(FInputKeyParams(EKeys::One,IE_Released,0.));
                    Test.TestTrue(TEXT("Number key leaves the equipped box in place"),
                        Box->GetActorLocation().Equals(BeforeNumberKey,1.));
                    PC->InputKey(FInputKeyParams(EKeys::A,IE_Pressed,1.));
                    break;
                case 16:
                    if (!Shows(TEXT("前往下一关"))) return false;
                    HUD->Click({W*.5+119*S,H*.5+96*S},*Box);
                    Test.TestTrue(TEXT("Next starts lift"),Box->Phase()==EPBPhase::RideOut);
                    break;
                case 15:
                    if (!Shows(TEXT("还差一格")) || !Shows(TEXT("按 A 或点击"))) return false;
                    PC->InputKey(FInputKeyParams(EKeys::A,IE_Released,0.));
                    PBWidgetTest::Click(*HUD,*Box,TEXT("Slot_DockA"));
                    break;
                }
                ++Step;
                Next=Now+.85;
                Deadline=Now+12.;
                return false;
            }
            return false;
        }
    private:
        FAutomationTestBase& Test;
        int32 Step=0,Captured=INDEX_NONE;
        bool NumberKeyDown=false;
        FVector BeforeNumberKey=FVector::ZeroVector;
        double Next=0,Deadline=FPlatformTime::Seconds()+30.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBIntroTest,"PushBox.Game.Intro",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)

bool FPBIntroTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FIntroJourney(*this));
    return true;
}
#endif
