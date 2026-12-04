#include "Campaign/PBInventory.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    constexpr const TCHAR* ProgressSection=TEXT("PushBox.PairedCampaign");
}

void UPBInventory::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (FApp::IsUnattended()) return;
    ReadProgress(GGameUserSettingsIni);
}

void UPBInventory::ReadProgress(const FString& File)
{
    auto Read=[&File](const TCHAR* Key,TSet<FName>& Wins)
    {
        TArray<FString> Values;
        GConfig->GetArray(ProgressSection,Key,Values,File);
        for (const FString& Value:Values) Wins.Add(FName(*Value));
    };
    Read(TEXT("Normal"),NormalWins);
    Read(TEXT("Hard"),HardWins);
    Read(TEXT("Rewards"),Claimed);
    TArray<FString> Values;
    GConfig->GetArray(ProgressSection,TEXT("Collected"),Values,File);
    for (const auto& Id:Values) Collected.Add(Id);
    GConfig->GetBool(ProgressSection,TEXT("HasLibrary"),InitializedLibrary,File);
    Values.Reset();
    GConfig->GetArray(ProgressSection,TEXT("Library"),Values,File);
    for (const auto& Path:Values)
        if (auto* Type=LoadClass<UPBModule>(nullptr,*Path)) Owned.AddDefaulted_GetRef().Type=Type;
    GConfig->GetBool(ProgressSection,TEXT("AllOpen"),bAllOpen,File);
}

void UPBInventory::SaveProgress() const
{
    if (!FApp::IsUnattended()) WriteProgress(GGameUserSettingsIni);
}

void UPBInventory::WriteProgress(const FString& File) const
{
    auto Write=[&File](const TCHAR* Key,const TSet<FName>& Wins)
    {
        TArray<FString> Values;
        for (FName Id:Wins) Values.Add(Id.ToString());
        GConfig->SetArray(ProgressSection,Key,Values,File);
    };
    Write(TEXT("Normal"),NormalWins);
    Write(TEXT("Hard"),HardWins);
    Write(TEXT("Rewards"),Claimed);
    TArray<FString> Library;
    for (const auto& Item:Owned)
        if (!Item.Borrowed && !Item.Pending) Library.Add(Item.Type->GetPathName());
    GConfig->SetArray(ProgressSection,TEXT("Library"),Library,File);
    GConfig->SetArray(ProgressSection,TEXT("Collected"),Collected.Array(),File);
    GConfig->SetBool(ProgressSection,TEXT("HasLibrary"),InitializedLibrary,File);
    GConfig->SetBool(ProgressSection,TEXT("AllOpen"),bAllOpen,File);
    GConfig->Flush(false,File);
}

bool UPBInventory::Cleared(FName Id,bool Hard) const
{
    return (Hard ? HardWins : NormalWins).Contains(Id);
}

bool UPBInventory::CanPlay(const UPBCampaign& Campaign,int32 Index,bool Hard) const
{
    if (!Campaign.Floors.IsValidIndex(Index) || !Campaign.Floors[Index].Available[Hard]) return false;
    if (bAllOpen || Cleared(Campaign.Floors[Index].FloorId,Hard)) return true;
    const int32 Required=RequiredNormal(Campaign,Index,Hard);
    return Required==INDEX_NONE || NormalWins.Contains(Campaign.Floors[Required].FloorId);
}

int32 UPBInventory::RequiredNormal(const UPBCampaign& Campaign,int32 Index,bool Hard)
{
    for (int32 I=Hard ? Index : Index-1;I>=0;--I)
        if (Campaign.Floors[I].Available[0]) return I;
    return INDEX_NONE;
}

int32 UPBInventory::LastPlayableNormal(const UPBCampaign& Campaign) const
{
    for (int32 I=Campaign.Floors.Num()-1;I>=0;--I)
        if (CanPlay(Campaign,I,false)) return I;
    return INDEX_NONE;
}

bool UPBInventory::ReachedInOrder(const UPBCampaign& Campaign,int32 Index,bool Hard) const
{
    // Beating a later floor via All Open does not fill gaps in the normal route.
    for (int32 I=0;I<Index+int32(Hard);++I)
        if (Campaign.Floors[I].Available[0] && !NormalWins.Contains(Campaign.Floors[I].FloorId)) return false;
    return true;
}

void UPBInventory::ToggleAll()
{
    bAllOpen=!bAllOpen;
    SaveProgress();
}

void UPBInventory::PrepareSelection()
{
    Owned.RemoveAll([](const FPBItem& I){return I.Pending || I.Borrowed;});
    PendingPickups.Reset();
    for (auto& Item:Owned) { Item.Face=INDEX_NONE; Item.MountTurns=0; }
    EntryFaces.Reset();
    Orientation = EntryOrientation = FQuat::Identity;
}

void UPBInventory::RememberFloor(FName Id)
{
    (bHard ? LastHard : LastNormal)=Id;
    if (FApp::IsUnattended()) return;
    GConfig->SetString(TEXT("PushBox.Campaign"),bHard ? TEXT("HardLastFloor") : TEXT("LastFloor"),*Id.ToString(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

FName UPBInventory::RememberedFloor(bool Hard) const
{
    const FName Last=Hard ? LastHard : LastNormal;
    if (!Last.IsNone() || FApp::IsUnattended()) return Last;
    FString Value;
    GConfig->GetString(TEXT("PushBox.Campaign"),Hard ? TEXT("HardLastFloor") : TEXT("LastFloor"),Value,GGameUserSettingsIni);
    return FName(*Value);
}

FString UPBInventory::Grant(const TArray<FPBGrant>& Grants)
{
    TArray<FString> Names;
    for (const FPBGrant& Reward : Grants)
    {
        if (!Reward.Module) continue;
        FPBItem Item;
        Item.Type=Reward.Module;
        Owned.Add(Item);
        Names.Add(Item.Spec()->Label.ToString());
    }
    return FString::Join(Names,TEXT("、"));
}

FString UPBInventory::CollectExit(const APBRoom& Room)
{
    const auto* Floor=Room.Campaign->Floors.FindByPredicate([&Room](const FPBChapter& F){ return F.FloorId==Room.FloorId; });
    if (!Floor) return {};
    if (Room.bIndependent) return {};
    auto& Wins=Room.bHard ? HardWins : NormalWins;
    Wins.Add(Room.FloorId);
    for (auto& Item:Owned) Item.Pending=false;
    Collected.Append(PendingPickups);
    PendingPickups.Reset();
    FString Reward;
    if (!Claimed.Contains(Room.FloorId))
    {
        Claimed.Add(Room.FloorId);
        Reward=Grant(Floor->ExitGrants);
    }
    SaveProgress();
    return Reward;
}

bool UPBInventory::Available(const APBTile& Tile) const
{
    return Tile.Pickup && !Collected.Contains(Tile.PickupId) && !PendingPickups.Contains(Tile.PickupId);
}

FString UPBInventory::Pickup(const APBTile& Tile)
{
    if (!Available(Tile)) return {};
    PendingPickups.Add(Tile.PickupId);
    auto& Item=Owned.AddDefaulted_GetRef();
    Item.Type=Tile.Pickup;
    Item.Pending=true;
    return Item.Spec()->Label.ToString();
}

void UPBInventory::Arrive(const APBRoom& Room)
{
    bHard=Room.bHard;
    PendingPickups.Reset();
    Owned.RemoveAll([](const FPBItem& I){return I.Pending || I.Borrowed;});
    const auto& Floors=Room.Campaign->Floors;
    if (Room.bIndependent)
    {
        Owned.Reset();
        Grant(Room.BoardInventory);
        for (int32 I=0;I<Owned.Num();++I) Fit(I,Room.BoardInventory[I].PreferredFace);
    }
    else
    {
        if (!InitializedLibrary)
        {
            // Older saves only recorded wins. Reconstruct earned rewards once.
            Grant(Room.Campaign->StartingLibrary);
            for (const auto& F:Floors)
                if (NormalWins.Contains(F.FloorId) || HardWins.Contains(F.FloorId))
                {
                    Grant(F.ExitGrants);
                    Claimed.Add(F.FloorId);
                }
            InitializedLibrary=true;
            SaveProgress();
        }
        const int32 Index=Floors.IndexOfByPredicate([&](const FPBChapter& F){return F.FloorId==Room.FloorId;});
        if (bAllOpen && Index>=0 && !ReachedInOrder(*Room.Campaign,Index,bHard))
        {
            TMap<UClass*,int32> Remaining;
            for (const auto& Item:Owned) ++Remaining.FindOrAdd(Item.Type.Get());
            for (const auto& G:Room.BoardInventory)
                if (--Remaining.FindOrAdd(G.Module.Get())<0)
                {
                    auto& Item=Owned.AddDefaulted_GetRef();
                    Item.Type=G.Module;
                    Item.Borrowed=true;
                }
        }
    }
    EntryTurns.Reset();
    EntryFaces.Reset();
    for (FPBItem& Item : Owned)
    {
        EntryFaces.Add(Item.Face);
        EntryTurns.Add(Item.MountTurns);
        Item.ReadyAt = 0.;
    }
    EntryOrientation = Orientation;
}

void UPBInventory::RestoreEntry()
{
    PendingPickups.Reset();
    Owned.SetNum(EntryFaces.Num());
    Orientation = EntryOrientation;
    for (int32 I = 0; I < Owned.Num(); ++I)
    {
        Owned[I].Face = EntryFaces[I];
        Owned[I].MountTurns = EntryTurns[I];
        Owned[I].ReadyAt = 0.;
    }
}

int32 UPBInventory::OnFace(int32 Face) const
{
    return Face == INDEX_NONE ? INDEX_NONE : Owned.IndexOfByPredicate([Face](const FPBItem& Item){ return Item.Face == Face; });
}

bool UPBInventory::Fit(int32 Item, int32 Face)
{
    if (!Owned.IsValidIndex(Item) || Face < INDEX_NONE || Face >= 6) return false;
    const int32 Other = OnFace(Face);
    if (Other != INDEX_NONE) Owned[Other].Face = Owned[Item].Face;
    Owned[Item].Face = Face;
    return true;
}

