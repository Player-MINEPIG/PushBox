#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/Refit/PBRefitSession.h"
#include "World/PBRoom.h"
#include "PBHUD.generated.h"

class APBBox;
class APBArchivePreview;
class UPBSurface;
class UPBModule;

UCLASS()
class PUSHBOX_API APBHUD : public AHUD
{
    GENERATED_BODY()
public:
    APBHUD();
    virtual void DrawHUD() override;
    bool IsConfirmingDelete(const FString& Path) const { return !Path.IsEmpty() && PendingDeletePath==Path; }
    bool PaintCell(FIntPoint P,bool Right,bool Pressed);
    bool PaintInput(APlayerController& PC);
    bool Click(FVector2D Pixel, APBBox& Box);
    bool PullArchive(FVector2D Origin, APBBox& Box);
    void Scroll(int32 Direction);
    void Back();
    bool BlocksGameplay() const { return Overlay!=EOverlay::None; }
    bool IsRefitting() const { return Overlay==EOverlay::Refit; }
    UFUNCTION(BlueprintCallable) void OpenRefit();
    UFUNCTION(BlueprintCallable) void ChooseRefitFace(int32 Face);
    bool IsMapExpanded() const { return IsRefitting() && Station.bMap; }
    void AdvanceRefit(APBBox& Box,float Dt);
    void ReadRefitInput(APlayerController& PC,APBBox& Box);
    UFUNCTION(BlueprintCallable) void CycleRefit(int32 Delta);
    void AcceptRefit();
    UFUNCTION(BlueprintCallable) void OpenArchive();
    void OpenTileArchive(const APBTile* Tile);
    const FPBTileEntry* ViewedTile() const;
    UFUNCTION(BlueprintCallable) void ArchiveGroup(int32 Group);
private:
    enum class EOverlay { None, Menu, Guide, Refit, Archive, Floors, Library, Editor };
    enum class EAction { Rate, ToggleIntro, Map, Back, Menu, Guide, Resume, Refit, Archive, CloseArchive, Restart, Turn, Direction, Fire, PickFace, PickItem, CycleItem, ExitRefit, Group, Page, Floors, Section, Depart, Travel, Difficulty, UnlockAll, Align, Start, Title, Quit, Editor, Library, Board, Official, LeaveBoard, DeleteBoard };
    UPROPERTY() TMap<FName,TObjectPtr<class UPBScreen>> Screens;
    TSet<FName> VisiblePages;
    UPBScreen* ActivePage=nullptr;
    void ShowScreen(FName Name,int32 Order=0);
    void Layout(APBBox* Box);
    void Control(FName Name,EAction Action,int32 Value=0);
    void HitPlate(const class UPBPlate* Frame,FVector2D P,FVector2D S,EAction Action,int32 Value);
    void RefitMap(const APBBox& Box);
    void BoardScreen();
    void OfficialScreen();
    void OfficialCommand(int32 Id);
    friend class FOfficialJourney;
    bool DragOfficial(APlayerController& PC);
    bool OfficialPointer(FVector2D Point,bool Pressed,bool Down);
    void OfficialNumber(const FString& Value);
    enum class EOfficialEdit { None, Load, Write, Insert, Move };
    EOfficialEdit OfficialEdit=EOfficialEdit::None;
    bool bOfficial=false,bOfficialHard=false;
    int32 OfficialPage=0,SourceRow=INDEX_NONE,TargetRow=INDEX_NONE,DragRow=INDEX_NONE,DropRow=INDEX_NONE;
    void BoardCommand(int32 Id);
    void LeaveBoard();
    void RenameBoard(bool Hint);
    class UPBBoards* Boards() const;
    UPBCampaign* CatalogCampaign() const;
    EOverlay LibraryReturn=EOverlay::Floors;
    int32 Brush=-1, PalettePage=0, PartPage=0, Pending=0;
    FString PendingDeletePath;
    bool Painting=false, Erasing=false;
    double BoardYaw=24., BoardPitch=32.;
    TOptional<FVector2D> OrbitMouse;
    FIntPoint LastPaint=FIntPoint::ZeroValue;
    UPROPERTY(Transient) TObjectPtr<class UUserWidget> NameDialog;
    bool bEditingHint=false;
    int32 EditStep=INDEX_NONE;
    FString* DraftStep(int32 Index,FString* Stop=nullptr);
    void StepEditor();
    UFUNCTION() void CommitBoardText(const FText& Text,ETextCommit::Type Method);
    void TurnMount(APBBox& Box,int32 Delta);
    struct FButton
    {
        FBox2D Bounds;
        EAction Action;
        int32 Value;
        float Slant;
        bool Contains(FVector2D Pixel) const;
    };
    TArray<FButton> Buttons;
    FBox2D Cassette{ForceInit};
    FBox2D ArchiveOrigin{ForceInit};
    EOverlay Overlay=EOverlay::None;
    float Scale=1, Width=1280, Height=720, Unroll=0;
    bool bClosing=false;
    double LastDraw=0;
    double TerrainEnteredAt=-1;
    TWeakObjectPtr<const APBTile> ShownTile;
    FPBRefitSession Station;
    int32 GroupIndex=0, Entry=0;
    UPROPERTY() TObjectPtr<APBArchivePreview> Preview;
    UPROPERTY() TObjectPtr<UTexture2D> RailTop;
    UPROPERTY() TObjectPtr<UTexture2D> RailBottom;
    UPROPERTY() TArray<FPBTileEntry> Surfaces;
    UPROPERTY() TArray<TSubclassOf<UPBModule>> Modules;
    void Flight(const APBBox& Box);
    static bool IsIntro(const APBBox& Box);
    static int32 WestFace(const APBBox& Box);
    bool Teaching(const APBBox& Box) const { return !bSkipIntro && IsIntro(Box); }
    bool bSkipIntro=false;
    bool bReadExit=false;
    bool bOpenedCatalog=false;
    bool bBrowsedModules=false;
    void Highlight(EAction Action,int32 Value=0);
    void IntroFlight(const APBBox& Box);
    void Compass(const APBBox& Box,float X,float Y);
    void HiddenModules(const APBBox& Box);
    void Arrow(FVector2D Start,FVector2D End,FLinearColor Color);
    void Dock(const APBBox& Box,int32 Side);
    void Menu(const APBBox& Box);
    struct FGuidePage
    {
        FString Stop;
        TArray<FString> Faces, Steps;
        int32 First=1;
        bool bContinued=false;
    };
    TArray<FGuidePage> GuidePages;
    TWeakObjectPtr<const APBRoom> GuideRoom;
    FString GuideId;
    int32 GuideIndex=0;
    void OpenGuide(const APBBox& Box);
    void ChangeGuidePage(int32 Delta);
    void Guide(const APBBox& Box);
    void OpenDirectory(const APBBox& Box,bool Opposite=false);
    void FloorDirectory();
    UPROPERTY() TObjectPtr<UPBCampaign> DirectoryCampaign;
    EOverlay DirectoryReturn=EOverlay::None;
    bool bBrowseHard=false;
    int32 FloorSection = 0;
    void Refit(const APBBox& Box);
    void SelectRefitSlot(int32 Slot);
    void RefitPicker(const APBBox& Box);
    void MarkRefitFace(const APBBox& Box,int32 Face,FLinearColor Tint);
    FVector2D RefitScreen(FVector WorldPoint);
    void Archive(const APBBox& Box);
    void Rail(UTexture2D* Strip,float X,float Y,float W,float H);
    void Inspect();
    void Page(int32 Delta);
    void Hit(float X,float Y,float W,float H,EAction Action,int32 Value=0,bool Framed=false);
    void Rect(float X,float Y,float W,float H,FLinearColor Color);
    void Line(FVector2D A,FVector2D B,FLinearColor Color,float Thickness=1);
    void Panel(float X,float Y,float W,float H,FLinearColor Border,bool bLit=false);
    void Label(const FString& Text,float X,float Y,float Size=1,FLinearColor Color=FLinearColor::White,bool Centered=false,bool CenterY=false);
    void Button(float X,float Y,float W,float H,const FString& Text,EAction Action,int32 Value=0,bool Active=false);
    void Sprite(UTexture* Tex,float X,float Y,float Size);
};

