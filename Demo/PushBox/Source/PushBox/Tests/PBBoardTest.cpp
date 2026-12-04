#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Boards/PBBoards.h"
#include "Player/PBBox.h"
#include "UI/PBHUD.h"
#include "UnrealClient.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/EditableTextBox.h"

namespace
{
    class FBoardJourney : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        int32 Step=0,DeleteRow=0;
        double Next=FPlatformTime::Seconds()+.5,Deadline=Next+45.;
        FString File;
    public:
        explicit FBoardJourney(FAutomationTestBase& T):Test(T) {}
        virtual ~FBoardJourney() override
        {
            if (!File.IsEmpty()) IFileManager::Get().Delete(*File);
        }
        bool Update() override
        {
            const double Now=FPlatformTime::Seconds();
            if (Now>Deadline) { Test.AddError(FString::Printf(TEXT("Board journey timed out at %d"),Step)); return true; }
            if (Now<Next) return false;
            for (const auto& Context:GEngine->GetWorldContexts())
            {
                auto* W=Context.World();
                auto* PC=W && W->IsGameWorld() ? W->GetFirstPlayerController() : nullptr;
                auto* Box=PC ? Cast<APBBox>(PC->GetPawn()) : nullptr;
                auto* H=PC ? Cast<APBHUD>(PC->GetHUD()) : nullptr;
                if (!Box || !H) continue;
                auto* S=Box->GetGameInstance()->GetSubsystem<UPBBoards>();
                int32 X,Y;
                PC->GetViewportSize(X,Y);
                const double Scale=FMath::Min(X/1220.,Y/710.);
                const double Width=X/Scale,Height=Y/Scale;
                auto Click=[&](double A,double B){ Test.TestTrue(TEXT("HUD accepts click"),H->Click({A*Scale,B*Scale},*Box)); };
                switch (Step)
                {
                case 0: Click(Width*.13+100,Height*.43+151); break;
                case 1:
                    if (!S->HasDraft) { Test.AddError(TEXT("Title did not open editor")); return true; }

                    H->PaintCell({1,0},false,true);
                    H->PaintCell({1,3},false,false);
                    for (int32 Col=0;Col<=3;++Col)
                        Test.TestTrue(TEXT("Drag fills each crossed cell"),S->Draft.Tiles.Contains({1,Col,0}));
                    Click(Width-330,39);
                    Test.TestEqual(TEXT("One undo removes entire stroke"),S->Draft.Tiles.Num(),3);
                    Click(Width-245,39);
                    Test.TestTrue(TEXT("Redo restores stroke"),S->Draft.Tiles.Contains({1,3,0}) && S->Draft.Tiles.Num()==6);
                    Click(Width-330,39);
                    File=UPBBoards::Folder()/(FGuid::NewGuid().ToString()+TEXT(".json"));
                    Click(Width/2+25,98);
                    Click(Width/2+145,98);
                    Test.TestTrue(TEXT("Layer and oblique controls"),S->Layer==1 && S->SideView);
                    Step=99;
                    Next=Now+.45;
                    return false;
                case 99:
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardGridAboveLowerFloor"),true,false);
                    Step=100;
                    Next=Now+.35;
                    return false;
                case 100:
                    H->PaintCell({2,0},false,true);
                    Test.TestFalse(TEXT("Cannot roof the exit"),S->Draft.Tiles.Contains({2,0,1}));
                    H->PaintCell({1,0},false,true);
                    Test.TestTrue(TEXT("Two decks share XY"),S->Draft.Tiles.Contains({1,0,1}) && S->Draft.Tiles.Contains({1,0,0}));
                    Test.TestTrue(TEXT("Save layered draft"),S->Draft.Write(File));
                    Step=101;
                    Next=Now+.45;
                    return false;
                case 101:
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardLayerView"),true,false);
                    Step=102;
                    Next=Now+.35;
                    return false;
                case 102:
                    Step=1;
                    {
                        FPBBoard Copy;
                        Test.TestTrue(TEXT("Read both heights"),Copy.Read(File) && Copy.Tiles.Contains({1,0,1}) && Copy.Tiles.Contains({1,0,0}));
                        const FPBCell Roof=Copy.Tiles.FindRef({1,0,1});
                        Copy.Tiles.Add({2,0,4},Roof);
                        Test.TestFalse(TEXT("Imported roof rejected"),S->Validate(Copy).IsEmpty());
                    }
                    H->PaintCell({1,0},true,true);
                    Click(Width/2-170,98);
                    Click(Width/2+145,98);
                    S->File=File;
                    Click(390,39);
                    {
                        TArray<UUserWidget*> Pages;
                        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W,Pages,UUserWidget::StaticClass(),true);
                        for (auto* Page:Pages)
                            if (auto* Field=Cast<UEditableTextBox>(Page->GetWidgetFromName(TEXT("Entry"))))
                                Field->OnTextCommitted.Broadcast(FText::FromString(TEXT("本机往返测试")),ETextCommit::OnEnter);
                    }
                    Test.TestEqual(TEXT("UMG title field updates the draft"),S->Draft.Title,FString(TEXT("本机往返测试")));
                    Click(Width-156,39);
                    break;
                case 2:
                {
                    FPBBoard Read;
                    Test.TestTrue(TEXT("Saved UTF-8 board reads back"),Read.Read(File) && Read.Title==S->Draft.Title);
                    S->Draft.Title=TEXT("未保存的试玩");
                    Click(Width-61,39);
                    break;
                }
                case 3:
                    if (!Box->Floor() || !Box->Settled()) return false;
                    Test.TestTrue(TEXT("Preview uses draft and separate inventory"),Box->Floor()->bIndependent &&
                        Box->Floor()->Title.ToString()==S->Draft.Title && Box->Inventory()!=Box->GetGameInstance()->GetSubsystem<UPBInventory>());
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardPlayHUD"),true,false);
                    Box->Fit(0,1);
                    Box->Fire(0);
                    break;
                case 4:
                    if (!Box->Settled() || Box->CooldownLeft(0)>0) return false;
                    Box->Fire(0);
                    break;
                case 5:
                    if (Box->Phase()!=EPBPhase::Complete) return false;
                    Test.TestFalse(TEXT("Independent win is not a campaign win"),Box->Inventory()->Cleared(TEXT("Independent"),false));
                    Click(Width*.5,Height*.52+22);
                    break;
                case 6:
                    if (!Box->IsTitle() || !H->BlocksGameplay()) return false;
                    Test.TestEqual(TEXT("Unsaved draft survives travel"),S->Draft.Title,FString(TEXT("未保存的试玩")));
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardEditor"),true,false);
                    S->Dirty=false;
                    break;
                case 7: H->Back(); break;
                case 8: Click(Width*.13+100,Height*.43+90); break;
                case 9: Click(Width-94,42); break;
                case 10:
                {
                    const int32 I=S->Files.IndexOfByPredicate([this](const FPBBoardFile& F){return F.Path==File;});
                    if (I<0) { Test.AddError(TEXT("Local file missing from library")); return true; }
                    S->Page=I/8;
                    break;
                }
                case 11:
                {
                    const int32 I=S->Files.IndexOfByPredicate([this](const FPBBoardFile& F){return F.Path==File;});
                    Click(Width*.5+335,173+(I%8)*53);
                    break;
                }
                case 12:
                    if (!Box->Floor() || !Box->Settled()) return false;
                    Test.TestEqual(TEXT("Library loads disk version"),Box->Floor()->Title.ToString(),FString(TEXT("本机往返测试")));
                    H->Back();
                    break;
                case 13: Click(Width*.5,Height*.5+139); break;
                case 14:
                {
                    if (!Box->IsTitle() || !H->BlocksGameplay()) return false;
                    const int32 I=S->Files.IndexOfByPredicate([this](const FPBBoardFile& F){return F.Path==File && !F.Official;});
                    if (I<0 || S->Page!=I/8) { Test.AddError(TEXT("Test board is not visible")); return true; }
                    DeleteRow=173+(I%8)*53;
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardLocalList"),true,false);
                    break;
                }
                case 15: Click(Width*.5+85,DeleteRow); break;
                case 16:
                    Test.TestTrue(TEXT("First click keeps file"),FPaths::FileExists(File));
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardDeletePrompt"),true,false);
                    break;
                case 17: Click(Width*.5-83,Height*.5+57); break;
                case 18:
                    Test.TestTrue(TEXT("Cancel keeps file"),FPaths::FileExists(File));
                    Click(Width*.5+85,DeleteRow);
                    break;
                case 19: H->Back(); break;
                case 20:
                    Test.TestTrue(TEXT("Back cancels deletion"),FPaths::FileExists(File));
                    Click(Width*.5+85,DeleteRow);
                    break;
                case 21:
                    if (!H->IsConfirmingDelete(File)) { Test.AddError(TEXT("Expected confirmation for test file only")); return true; }
                    Click(Width*.5+83,Height*.5+57);
                    break;
                case 22:
                    Test.TestFalse(TEXT("Confirmed file removed"),FPaths::FileExists(File));
                    Test.TestFalse(TEXT("Library refreshed"),S->Files.ContainsByPredicate([this](const FPBBoardFile& F){return F.Path==File;}));
                    Test.TestTrue(TEXT("Open draft detached from deleted file"),S->File.IsEmpty() && S->Dirty);
                    Click(Width*.5-172,108);
                    break;
                case 23:
                    Test.TestTrue(TEXT("Official templates available"),S->BrowseOfficial && !S->Files.IsEmpty());
                    for (const auto& F:S->Files)
                    {
                        FPBBoard B;
                        Test.TestTrue(F.Title,S->ReadTemplateOrFile(F,B) && S->Validate(B).IsEmpty());
                    }
                    FScreenshotRequest::RequestScreenshot(TEXT("BoardLibrary"),true,false);
                    return true;
                }
                ++Step;
                Next=Now+.55;
                return false;
            }
            return false;
        }
    };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBBoardTest,"PushBox.Game.Boards",EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FPBBoardTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FBoardJourney(*this));
    return true;
}
#endif
