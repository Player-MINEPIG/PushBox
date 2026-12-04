#include "Boards/PBBoards.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"

void UPBBoards::Catalog(UPBCampaign* Campaign)
{
    if (!Brushes.IsEmpty()) return;
    auto AddSurface=[this](UPBSurface* S){ if (S) Surfaces.Add(S->GetPathName(),S); };
    auto AddType=[this](UClass* C){
        if (C && C->IsChildOf(UPBModule::StaticClass()) && !C->HasAnyClassFlags(CLASS_Abstract|CLASS_NewerVersionExists|CLASS_Deprecated))
            Types.Add(C->GetPathName(),C);
    };
    for (auto S:Campaign->SurfaceLibrary) AddSurface(S);
    for (const auto& F:Campaign->Floors)
    {
        for (auto G:F.ArrivalGrants) AddType(G.Module);
        for (auto G:F.ExitGrants) AddType(G.Module);
    }
    TArray<UClass*> Native;
    GetDerivedClasses(UPBModule::StaticClass(),Native,true);
    for (auto C:Native) if (C->HasAnyClassFlags(CLASS_Native)) AddType(C);
    auto& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
    TArray<FAssetData> Assets;
    Registry.GetAssetsByClass(UPBSurface::StaticClass()->GetClassPathName(),Assets,true);
    for (const auto& A:Assets)
        if (A.PackageName.ToString().StartsWith(TEXT("/Game/"))) AddSurface(Cast<UPBSurface>(A.GetAsset()));
    Assets.Reset();
    Registry.GetAssetsByPath(TEXT("/Game/PushBox/Modules"),Assets,true);
    for (const auto& A:Assets)
    {
        const FName Kind=A.AssetClassPath.GetAssetName();
        if (Kind==TEXT("Blueprint") || Kind==TEXT("BlueprintGeneratedClass"))
        {
            FString Path=A.GetSoftObjectPath().ToString();
            if (Kind==TEXT("Blueprint")) Path+=TEXT("_C");
            AddType(LoadClass<UPBModule>(nullptr,*Path));
        }
    }
    Surfaces.GetKeys(Brushes);
    Types.GetKeys(Parts);
    Brushes.Sort([](const FString& A,const FString& B){
        auto Rank=[](const FString& Key){
            if (Key.EndsWith(TEXT(".LiftStart"))) return 0;
            if (Key.EndsWith(TEXT(".LiftExit"))) return 1;
            if (Key.EndsWith(TEXT(".Deck"))) return 2;
            return 3;
        };
        return Rank(A)==Rank(B) ? A<B : Rank(A)<Rank(B);
    });
    Parts.Sort();
}

FString UPBBoards::Folder() { return FPaths::ProjectSavedDir()/TEXT("Boards"); }
FString UPBBoards::Official(FName Id,bool Hard)
{
    return FPaths::ProjectDir()/TEXT("Design/Boards")/(Id.ToString()+(Hard ? TEXT("_Hard.json") : TEXT(".json")));
}

FString UPBBoards::Validate(const FPBBoard& B) const
{
    if (B.Title.TrimStartAndEnd().IsEmpty()) return TEXT("请填写关卡名称");
    if (B.Tiles.Num()>4096 || B.Modules.Num()>128) return TEXT("最多 4096 格、128 件组件");
    int32 Starts=0,Ends=0;
    for (const auto& E:B.Tiles)
    {
        if (E.Key.Z<0 || E.Key.Z>16) return TEXT("层数超出范围");
        if (E.Value.Exit)
            for (int32 Z=E.Key.Z+1;Z<=16;++Z)
                if (B.Tiles.Contains({E.Key.X,E.Key.Y,Z})) return TEXT("终点正上方必须留空");
        if (E.Key.X < -512 || E.Key.X>512 || E.Key.Y < -512 || E.Key.Y>512) return TEXT("坐标超出范围");
        if (!Surfaces.Contains(E.Value.Surface)) return TEXT("找不到地块资源");
        if (!E.Value.Pickup.IsEmpty() && !Types.Contains(E.Value.Pickup)) return TEXT("找不到地块上的组件资源");
        Starts+=E.Value.Start;
        Ends+=E.Value.Exit;
        if (E.Value.Start && E.Value.Exit) return TEXT("起点与终点不能重合");
    }
    if (Starts!=1 || Ends!=1) return TEXT("请各放置一个起点和终点");
    TSet<int32> Used;
    for (const auto& M:B.Modules)
    {
        if (!Types.Contains(M.Type)) return TEXT("找不到组件资源");
        if (M.Face < -1 || M.Face>5 || Used.Contains(M.Face)) return TEXT("初始安装面冲突");
        if (M.Face>=0) Used.Add(M.Face);
    }
    return {};
}

bool UPBBoards::Install(APBRoom& Room,const FPBBoard& B,bool Local)
{
    if (!Validate(B).IsEmpty()) return false;
    ActiveGuide=B.Solution;
    if (ActiveGuide.ItemTypes.IsEmpty())
        for (const auto& Part:B.Modules) ActiveGuide.ItemTypes.Add(Part.Type);
    Room.bHasBoardInventory=true;
    Room.BoardInventory.Reset();
    for (const auto& M:B.Modules)
    {
        auto& G=Room.BoardInventory.AddDefaulted_GetRef();
        G.Module=Types[M.Type];
        G.PreferredFace=M.Face;
    }
    if (Local)
    {
        Room.bIndependent=true;
        Room.bHard=false;
        Room.FloorId=TEXT("Independent");
        Room.Campaign=NewObject<UPBCampaign>(&Room);
        auto& F=Room.Campaign->Floors.AddDefaulted_GetRef();
        F.FloorId=Room.FloorId;
        F.ArrivalGrants=Room.BoardInventory;
        for (const auto& E:B.Tiles) Room.Campaign->SurfaceLibrary.AddUnique(Surfaces[E.Value.Surface]);
    }
    Room.Title=FText::FromString(B.Title);
    Room.Hint=FText::FromString(B.Hint);
    Room.bSealGyro=B.Seal;
    UWorld* World=Room.GetWorld();
    for (TActorIterator<APBTile> It(World);It;++It) It->Destroy();
    for (const auto& E:B.Tiles)
    {
        const FTransform T(FVector(E.Key.X*Room.CellSize,E.Key.Y*Room.CellSize,E.Key.Z*Room.CellSize));
        auto* Tile=World->SpawnActorDeferred<APBTile>(APBTile::StaticClass(),T);
        Tile->Surface=Surfaces[E.Value.Surface];
        Tile->bTurnSocket=E.Value.Socket;
        Tile->bRollContact=E.Value.Roll;
        Tile->Pickup=Types.FindRef(E.Value.Pickup);
        Tile->FinishSpawning(T);
        if (E.Value.Start) Room.StartTile=Tile;
        if (E.Value.Exit) Room.ExitTile=Tile;
    }
    return true;
}

void UPBBoards::OpenGame(UObject* Context,const FString& Options)
{
    UGameplayStatics::OpenLevel(Context,TEXT("/Game/PushBox/Maps/Game"),true,Options);
}

void UPBBoards::Travel(UObject* Context,UPBCampaign* Campaign,int32 Index,bool Hard)
{
    if (Campaign && Campaign->Floors.IsValidIndex(Index))
        OpenGame(Context,FString::Printf(TEXT("PBIndex=%d?PBHard=%d"),Index,int32(Hard)));
}

bool UPBBoards::ReadTemplateOrFile(const FPBBoardFile& Entry,FPBBoard& Board) const
{
    if (!Entry.Official) return Board.Read(Entry.Path);
    return RuntimeCampaign && RuntimeCampaign->Floors.IsValidIndex(Entry.Index) &&
        ReadFloor(RuntimeCampaign->Floors[Entry.Index],Entry.Hard,Board);
}

void UPBBoards::Refresh(UPBCampaign* Campaign,bool OfficialList)
{
    BrowseOfficial=OfficialList;
    Files.Reset();
    if (OfficialList)
    {
        for (int32 Index=0;Index<Campaign->Floors.Num();++Index)
            for (bool Hard:{false,true})
            {
                const auto& F=Campaign->Floors[Index];
                if (!F.Available[Hard]) continue;
                const FString Label=FString::Printf(TEXT("%s   %02d  %s"),Hard ? TEXT("困难") : TEXT("普通"),Index+1,*F.Name[Hard]);
                Files.Add(FPBBoardFile{FString(),Label,true,false,Index,Hard});
            }
    }
    else
    {
        TArray<FString> Names;
        IFileManager::Get().FindFiles(Names,*(Folder()/TEXT("*.json")),true,false);
        Names.Sort();
        for (const auto& Name:Names)
        {
            FPBBoard B;
            const FString Path=Folder()/Name;
            const bool Read=B.Read(Path);
            Files.Add(FPBBoardFile{Path,Read ? B.Title : TEXT("格式错误  ")+Name,false,Read && B.Published()});
        }
    }
    Page=FMath::Clamp(Page,0,FMath::Max(0,(Files.Num()-1)/8));
}

void UPBBoards::Edit(FPBBoard Board,FString Path)
{
    Draft=MoveTemp(Board);
    File=MoveTemp(Path);
    Past.Reset();
    Future.Reset();
    HasDraft=true;
    Dirty=false;
    Notice.Reset();
    FIntPoint Min(512,512),Max(-512,-512);
    Layer=0;
    SideView=false;
    for (auto& E:Draft.Tiles)
    {
        const FIntPoint XY(E.Key.X,E.Key.Y);
        Min=Min.ComponentMin(XY);
        Max=Max.ComponentMax(XY);
        if (E.Value.Start) Layer=E.Key.Z;
    }
    Center=(Min+Max)/2;
    Zoom=FMath::Clamp(440/FMath::Max(1,(Max-Min).GetMax()+3),12,54);
}

bool UPBBoards::SaveDraft()
{
    if (Draft.Title.TrimStartAndEnd().IsEmpty()) { Notice=TEXT("请填写关卡名称"); return false; }
    const FString Path=File.IsEmpty() ? Folder()/(FGuid::NewGuid().ToString()+TEXT(".json")) : File;
    if (!Draft.Write(Path)) { Notice=TEXT("保存失败，请检查本机目录或文件大小"); return false; }
    File=Path;
    Dirty=false;
    const FString Issue=Validate(Draft);
    Notice=!Issue.IsEmpty() ? TEXT("草稿已保存，试玩前")+Issue :
        Draft.Published() ? TEXT("已保存到本机，通关验证仍有效") : TEXT("已保存本机草稿");
    return true;
}

void UPBBoards::Snapshot()
{
    if (Past.Num()>=64) Past.RemoveAt(0);
    Past.Add(Draft);
    Future.Reset();
    Dirty=true;
    Notice.Reset();
}

void UPBBoards::Undo(bool Forward)
{
    auto& Source=Forward ? Future : Past;
    if (Source.IsEmpty()) return;
    (Forward ? Past : Future).Add(MoveTemp(Draft));
    Draft=Source.Pop();
    Dirty=true;
    Notice.Reset();
}
