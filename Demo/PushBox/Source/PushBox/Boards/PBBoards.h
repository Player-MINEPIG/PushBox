#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/PBRoom.h"
#include "PBBoards.generated.h"

struct FPBCell
{
    FString Surface;
    bool Start=false, Exit=false, Socket=false, Roll=false;
    FString Pickup;
};
struct FPBPart
{
    FString Type;
    int32 Face=-1;
};
enum class EPBOperation : uint8 { Fit, Align, Fire };

struct FPBRecordedInput
{
    int32 Frame=0;
    EPBOperation Op=EPBOperation::Fire;
    int32 Item=0, Value=0;
};

struct FPBGuideStage
{
    FString Stop;
    TArray<FString> Faces, Steps;
};

struct FPBSolution
{
    TArray<FString> ItemTypes;
    FString Layout;
    int32 FinishFrame=0;
    TArray<FPBRecordedInput> Inputs;
    TArray<FPBGuideStage> Stages;
};

struct FPBBoard
{
    FString Title, Hint;
    bool Seal=false;
    TMap<FIntVector,FPBCell> Tiles;
    TArray<FPBPart> Modules;
    FPBSolution Solution;
    FString LayoutKey() const;
    bool Published() const { return !Solution.Stages.IsEmpty(); }
    bool FromJson(const TSharedPtr<class FJsonObject>& Root);
    TSharedRef<FJsonObject> ToJson() const;
    bool Read(const FString& File);
    bool Write(const FString& File) const;
};
struct FPBBoardFile
{
    FString Path, Title;
    bool Official=false, Published=false;
    int32 Index=INDEX_NONE;
    bool Hard=false;
};
enum class EPBReturn { None, Editor, Library };

UCLASS()
class UPBBoards : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UPROPERTY() TMap<FString,TObjectPtr<UPBSurface>> Surfaces;
    UPROPERTY() TMap<FString,TSubclassOf<UPBModule>> Types;
    TArray<FString> Brushes, Parts;
    void Catalog(UPBCampaign* Campaign);
    static void OpenGame(UObject* Context,const FString& Options);
    static void Travel(UObject* Context,UPBCampaign* Campaign,int32 Index,bool Hard);
    static FString Folder();
    static FString Official(FName Id,bool Hard);
    FString Validate(const FPBBoard& Board) const;
    bool Install(APBRoom& Room,const FPBBoard& Board,bool Local);
    bool ReadTemplateOrFile(const FPBBoardFile& FileEntry,FPBBoard& Board) const;
    void Refresh(UPBCampaign* Campaign,bool OfficialList);
    void Edit(FPBBoard Board,FString Path);
    bool SaveDraft();
    void Snapshot();
    void Undo(bool Forward);
    FPBBoard Draft, Playing;
    FPBSolution ActiveGuide;
    UPBCampaign* CampaignFor(UPBCampaign* Base);
    bool CanEditOfficial() const;
    bool WriteOfficial(int32 Source,int32 Position,bool Hard,bool MoveOnly);
    static bool ReadFloor(const FPBChapter& Floor,bool Hard,FPBBoard& Board);
    UPROPERTY(Transient) TObjectPtr<UPBCampaign> RuntimeCampaign;
    FString ManifestPath() const;
#if WITH_DEV_AUTOMATION_TESTS
    FString TestManifest;
#endif
    FString ManifestText;
    bool ManifestValid=false;
    TArray<FPBBoard> Past, Future;
    TArray<FPBBoardFile> Files;
    FString File, Notice;
    bool HasDraft=false, Dirty=false, FromEditor=false, BrowseOfficial=false;
    EPBReturn ReturnTo=EPBReturn::None;
    FIntPoint Center=FIntPoint::ZeroValue;
    // Session preference, shared across travel and independent board previews.
    double PlayRate=1.;
    void CycleRate() { PlayRate=PlayRate==1. ? .5 : PlayRate==.5 ? 2. : 1.; }
    int32 Layer=0;
    bool SideView=false;
    int32 Zoom=38, Page=0;
};
