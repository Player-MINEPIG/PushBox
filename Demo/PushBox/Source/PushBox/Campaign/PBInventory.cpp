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
    auto Read=[](const TCHAR* Key,TSet<FName>& Wins)
    {
        TArray<FString> Values;
        GConfig->GetArray(ProgressSection,Key,Values,GGameUserSettingsIni);
        for (const FString& Value:Values) Wins.Add(FName(*Value));
    };
    Read(TEXT("Normal"),NormalWins);
    Read(TEXT("Hard"),HardWins);
    GConfig->GetBool(ProgressSection,TEXT("AllOpen"),bAllOpen,GGameUserSettingsIni);
}

void UPBInventory::SaveProgress() const
{
    if (FApp::IsUnattended()) return;
    auto Write=[](const TCHAR* Key,const TSet<FName>& Wins)
    {
        TArray<FString> Values;
        for (FName Id:Wins) Values.Add(Id.ToString());
        GConfig->SetArray(ProgressSection,Key,Values,GGameUserSettingsIni);
    };
    Write(TEXT("Normal"),NormalWins);
    Write(TEXT("Hard"),HardWins);
    GConfig->SetBool(ProgressSection,TEXT("AllOpen"),bAllOpen,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

bool UPBInventory::Cleared(FName Id,bool Hard) const
{
    return (Hard ? HardWins : NormalWins).Contains(Id);
}

bool UPBInventory::CanPlay(const UPBCampaign& Campaign,int32 Index,bool Hard) const
{
    if (!Campaign.Floors.IsValidIndex(Index)) return false;
    if (bAllOpen) return true;
    if (Hard) return NormalWins.Contains(Campaign.Floors[Index].FloorId);
    return Index==0 || NormalWins.Contains(Campaign.Floors[Index-1].FloorId);
}

void UPBInventory::ToggleAll()
{
    bAllOpen=!bAllOpen;
    SaveProgress();
}

void UPBInventory::PrepareSelection()
{
    Owned.Reset();
    Claimed.Reset();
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
    if (!Wins.Contains(Room.FloorId))
    {
        Wins.Add(Room.FloorId);
        SaveProgress();
    }
    if (Claimed.Contains(Room.FloorId)) return {};
    Claimed.Add(Room.FloorId);
    return Grant(Floor->ExitGrants);
}

void UPBInventory::Arrive(const APBRoom& Room)
{
    if (Room.bFixedKit) PrepareSelection();
    bHard=Room.bHard;
    const bool Direct=Room.bHasBoardInventory && Owned.IsEmpty() && Claimed.IsEmpty();
    if (Direct)
    {
        const auto& Initial=Room.BoardInventory;
        Grant(Initial);
        for (int32 I=0;I<Initial.Num();++I) Fit(I,Initial[I].PreferredFace);
    }
    if (!Direct && Owned.IsEmpty()) Grant(Room.Campaign->Floors[0].ArrivalGrants);
    for (const FPBChapter& Floor : Room.Campaign->Floors)
    {
        if (Floor.FloorId==Room.FloorId) break;
        if (!Claimed.Contains(Floor.FloorId))
        {
            if (!Direct) Grant(Floor.ExitGrants);
            Claimed.Add(Floor.FloorId);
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

