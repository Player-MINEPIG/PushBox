#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "Equipment/PBModule.h"
#include "PBRoom.generated.h"

class APBBox;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EPBCircuit : uint8
{
    None, Beacon, Switch, BlueGate, AmberGate, Fuse, First, Second, Third
};

UENUM(BlueprintType)
enum class EPBDeckTrait : uint8 { Plain, Anchor, Reverse, Glide, Brake };

UCLASS(Blueprintable)
class PUSHBOX_API UPBSurface : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface") EPBDeckTrait Trait=EPBDeckTrait::Plain;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Circuit") EPBCircuit Circuit = EPBCircuit::None;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface") FText Label;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface", meta=(MultiLine=true)) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface") FLinearColor Color = FLinearColor(.2f,.32f,.38f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UMaterialInterface> DeckFinish;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface", meta=(ClampMin="0")) float Friction = 4.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface") bool bGrip = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface") bool bWorkshop = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface", meta=(ClampMin="0")) float PassageSpeed = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Surface", meta=(ClampMin="0")) float ReleaseSpeed = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance", meta=(ClampMin="0", ClampMax="5")) int32 Ribs = 0;
    double TurnSign() const { return Trait==EPBDeckTrait::Reverse ? -1. : 1.; }
    UFUNCTION(BlueprintImplementableEvent, Category="Surface") void OnEntered(APBBox* Box, FVector EntryDirection) const;
};

UCLASS()
class PUSHBOX_API APBTile : public AActor
{
    GENERATED_BODY()
public:
    APBTile();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tile") TObjectPtr<UPBSurface> Surface;
    UPROPERTY(EditAnywhere, Category="Tile") bool bTurnSocket = false;
    UPROPERTY(EditAnywhere, Category="Tile") bool bRollContact = false;
    UPROPERTY(Transient) TSubclassOf<UPBModule> Pickup;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    bool HasSocket() const { return bTurnSocket || (Surface && Surface->Trait==EPBDeckTrait::Reverse); }
    void DisplayCircuit(bool bActive);
    void DisplaySocket(bool bReady);
    void DisplayLift(bool bUnlocked);
    FString PickupId;
    void ShowRewards(const TArray<struct FPBGrant>& Grants);
    void ClearRewards();
    virtual void Tick(float Dt) override;
private:
    bool bLiftLocked=false;
    UPROPERTY() TObjectPtr<class UTextRenderComponent> Mark;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Spiral;
    void Style();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Chassis;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Deck;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stripes;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rewards;
};

// Socket and pressure-contact markings can share a square with any base surface.
USTRUCT()
struct FPBTileEntry
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UPBSurface> Surface;
    bool bSocket = false;
    bool bRoll = false;

    static FPBTileEntry From(const APBTile& Tile) { return {Tile.Surface,Tile.bTurnSocket,Tile.bRollContact}; }
    bool operator==(const FPBTileEntry& Other) const
    { return Surface==Other.Surface && bSocket==Other.bSocket && bRoll==Other.bRoll; }
    FString Name() const;
    FString Instructions() const;
};

USTRUCT(BlueprintType)
struct FPBGrant
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Grant") TSubclassOf<UPBModule> Module;
    // X+, X-, Y+, Y-, Z+, Z-. INDEX_NONE leaves the reward in storage.
    UPROPERTY(EditAnywhere, Category="Grant", meta=(ClampMin="-1",ClampMax="5")) int32 PreferredFace = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct FPBChapter
{
    GENERATED_BODY()
    TSharedPtr<struct FPBBoard> Override[2];
    FString Name[2];
    bool Available[2]={true,true};
    UPROPERTY(EditAnywhere, Category="Floor") FName FloorId;
    UPROPERTY(EditAnywhere, Category="Floor") FString Caption;
    UPROPERTY(EditAnywhere, Category="Floor") FString Section;
    UPROPERTY(EditAnywhere, Category="Floor") FString Lesson;
    UPROPERTY(EditAnywhere, Category="Floor") TArray<FPBGrant> ArrivalGrants;
    UPROPERTY(EditAnywhere, Category="Floor") TArray<FPBGrant> ExitGrants;
};

UCLASS()
class PUSHBOX_API UPBCampaign : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TArray<FPBGrant> StartingLibrary;
    UPROPERTY(EditAnywhere, Category="Campaign") TArray<FPBChapter> Floors;
    UPROPERTY(EditAnywhere, Category="Campaign") TArray<TObjectPtr<UPBSurface>> SurfaceLibrary;
};

UCLASS()
class PUSHBOX_API APBRoom : public AActor
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Room") FName FloorId;
    UPROPERTY(EditAnywhere, Category="Room") FText Title;
    UPROPERTY(EditAnywhere, Category="Room") bool bHard = false;
    UPROPERTY(EditAnywhere, Category="Room") bool bSealGyro = false;
    UPROPERTY(EditAnywhere, Category="Room", meta=(MultiLine=true)) FText Hint;
    UPROPERTY(EditInstanceOnly, Category="Room") TObjectPtr<APBTile> StartTile;
    UPROPERTY(EditInstanceOnly, Category="Room") TObjectPtr<APBTile> ExitTile;
    UPROPERTY(EditAnywhere, Category="Room") TObjectPtr<UPBCampaign> Campaign;
    bool bCustomBoard=false;
    bool bIndependent=false;
    bool bHasBoardInventory=false;
    UPROPERTY(Transient) TArray<FPBGrant> BoardInventory;
    int32 NextFloorIndex() const;
    bool HasNextFloor() const;
    static constexpr double CellSize = 100.;
    static FIntPoint Grid(const FVector& World);
    APBTile* At(FIntPoint Cell,int32 Height=0) const;
    bool Blocked(FVector Feet) const;
    bool ClearArc(FVector From,FVector To,double Rise) const;
    bool bLayered=false;
    int32 StartHeight=0;
    APBTile* PickTile(FVector Origin,FVector Ray,double MaxDistance) const;
    FVector BoardCenter = FVector::ZeroVector;
    double BoardSpan = 0.;
    const auto& MapTiles() const { return Tiles; }
    bool IndexTiles();
    bool CanEnter(const APBTile* Tile) const;
    void EnterCircuit(APBTile* Tile,bool bRolled=false);
    bool EngageSocket(APBTile* Tile);
    void DockCircuit(APBTile* Tile);
    void ResetCircuit();
    bool AllTargetsLit() const { return Lit.Num() == Targets; }
    bool ExitUnlocked() const { return RemainingBeacons==0; }
    FString CircuitStatus() const;
private:
    void ChangePhase();
    TSet<const APBTile*> Lit, Spent;
    const APBTile* LastDock = nullptr;
    APBTile* UsedSocket = nullptr;
    int32 Targets = 0, NextMark = 1;
    int32 BeaconCount=0, RemainingBeacons=0;
    bool bAmber = false, bHasGates = false;
    UPROPERTY() TMap<FIntVector,TObjectPtr<APBTile>> Tiles;
};

