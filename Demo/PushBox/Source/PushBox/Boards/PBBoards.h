#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/PBRoom.h"
#include "PBBoards.generated.h"

struct FPBCell
{
    FString Surface;
    bool Start=false, Exit=false, Socket=false, Roll=false;
};
struct FPBPart
{
    FString Type;
    int32 Face=-1;
};
struct FPBBoard
{
    FString Title, Hint;
    bool Seal=false;
    TMap<FIntVector,FPBCell> Tiles;
    TArray<FPBPart> Modules;
    bool Read(const FString& File);
    bool Write(const FString& File) const;
};
struct FPBBoardFile
{
    FString Path, Title;
    bool Official=false;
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
    void Refresh(UPBCampaign* Campaign,bool OfficialList);
    void Edit(FPBBoard Board,FString Path);
    void Snapshot();
    void Undo(bool Forward);
    FPBBoard Draft, Playing;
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
