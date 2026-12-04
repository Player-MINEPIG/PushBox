#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/PBRoom.h"
#include "PBInventory.generated.h"

USTRUCT()
struct FPBItem
{
    GENERATED_BODY()
    UPROPERTY() TSubclassOf<UPBModule> Type;
    int32 Face = INDEX_NONE;
    int32 MountTurns = 0;
    bool Borrowed=false, Pending=false;
    double ReadyAt = 0.;
    const UPBModule* Spec() const { return Type.GetDefaultObject(); }
};

UCLASS()
class PUSHBOX_API UPBInventory : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    bool Cleared(FName Id,bool Hard) const;
    static int32 RequiredNormal(const UPBCampaign& Campaign,int32 Index,bool Hard);
    int32 LastPlayableNormal(const UPBCampaign& Campaign) const;
    bool CanPlay(const UPBCampaign& Campaign,int32 Index,bool Hard) const;
    bool AllOpen() const { return bAllOpen; }
    void ToggleAll();
    void Arrive(const APBRoom& Room);
    FString CollectExit(const APBRoom& Room);
    bool HasReward(FName Floor) const { return Claimed.Contains(Floor); }
    bool Available(const APBTile& Tile) const;
    FString Pickup(const APBTile& Tile);
    void RestoreEntry();
    void PrepareSelection();
    void RememberFloor(FName Id);
    FName RememberedFloor(bool Hard) const;
    bool Fit(int32 Item, int32 Face);
    void Align(int32 Item,int32 Turns) { Owned[Item].MountTurns=(Turns%4+4)%4; }
    int32 OnFace(int32 Face) const;
    const TArray<FPBItem>& Items() const { return Owned; }
    void SetReadyAt(int32 Item, double Time) { Owned[Item].ReadyAt = Time; }
    FQuat Orientation = FQuat::Identity;
private:
    TSet<FName> NormalWins, HardWins;
    FName LastNormal,LastHard;
    bool bAllOpen=false;
    void SaveProgress() const;
    UPROPERTY() TArray<FPBItem> Owned;
    TSet<FName> Claimed;
    TSet<FString> Collected, PendingPickups;
    bool InitializedLibrary=false;
    friend class FPickupJourney;
    void ReadProgress(const FString& File);
    void WriteProgress(const FString& File) const;
    bool ReachedInOrder(const UPBCampaign& Campaign,int32 Index,bool Hard) const;
    TArray<int32> EntryFaces;
    TArray<int32> EntryTurns;
    bool bHard = false;
    FString Grant(const TArray<FPBGrant>& Grants);
    FQuat EntryOrientation = FQuat::Identity;
};

