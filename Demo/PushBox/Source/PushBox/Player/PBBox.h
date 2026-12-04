#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Campaign/PBInventory.h"
#include "Player/PBJellyMotion.h"
#include "Boards/PBBoards.h"
#include "PBBox.generated.h"

class UCameraComponent;
enum class EPBPhase { RideIn, Free, Roll, Return, Cross, Pivot, Vault, DropIn, RideOut, Complete };
enum class EPBPublishPhase { None, Recording, Verifying, Passed, Failed };
enum class EPBScreenSide : uint8 { Up, Left, Down, Right };

UCLASS()
class PUSHBOX_API APBBox : public APawn
{
    GENERATED_BODY()
public:
    APBBox();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintCallable,Category="Motion") bool ApplyGridImpulse(FVector Impulse);
    UFUNCTION(BlueprintCallable,Category="Motion") bool RollOneCell(FVector Direction);
    UFUNCTION(BlueprintCallable,Category="Motion") void Brake();
    UFUNCTION(BlueprintCallable, Category="Module") void Fire(int32 Item);
    bool DriveRoller(FVector Outward);
    bool Pivot(FVector Outward);
    FVector RollerDirection(int32 Face,int32 Turns) const;
    FString RollerHeading(int32 Face,int32 Turns) const;
    void AlignRoller(int32 Id,int32 Turns);
    bool PullToAnchor(FVector Outward);
    bool Vault(FVector Outward);
    void Restart();
    void TurnCamera(int32 Steps);
    int32 FaceForScreen(EPBScreenSide Side) const;
    void FireDirection(EPBScreenSide Side);
    FVector FaceNormal(int32 Face) const { return Rotation.RotateVector(Normal(Face)); }
    void DressFaces(int32 PreviewFace=INDEX_NONE, int32 PreviewItem=INDEX_NONE,int32 PreviewTurns=INDEX_NONE);
    void PresentRefit(float Flight,float Focus,int32 Face);
    FVector RefitPoint(FVector Local) const;
    FVector RefitSocket(int32 Face) const;
    int32 RefitFaceHit(FVector Origin,FVector Ray) const;
    double CameraYaw() const { return Yaw; }
    const UPBSurface* SurfaceHere() const;
    static const TCHAR* DirectionName(int32 Axis);
    bool CanRefit() const;
    bool IsTitle() const { return bTitle; }
    UFUNCTION(BlueprintCallable, Category="Module") void Fit(int32 Item, int32 Face);
    bool Settled() const;
    FString FaceName(int32 LocalFace) const;
    double CooldownLeft(int32 Item) const;
    int32 FaceHit(FVector RayOrigin, FVector RayDirection,double* HitDistance=nullptr) const;
    const APBTile* TileHere() const { return bGround ? Under() : nullptr; }
    static FVector Normal(int32 LocalFace);
    EPBPhase Phase() const { return State; }
    const APBRoom* Floor() const { return Room; }
    const UPBInventory* Inventory() const { return Stock; }
    const FString& Feedback() const { return LastFeedback; }
    EPBPublishPhase PublishPhase() const { return Publication; }
    int32 Destination(bool Next) const;
    bool Depart(int32 Index,bool Hard,bool KeepEquipment);
private:
    static int32 LocalFaceHit(FVector O,FVector D,double* HitDistance=nullptr);
    static constexpr double FixedStep=1./120.;
    void SimulateFrame();
    void Step(double Dt);
    void ResetAttempt();
    void Accepted(EPBOperation Op,int32 Item,int32 Value=0,bool WasSettled=false);
    void DescribeAction(int32 Item,bool WasSettled);
    void VerifyFrames();
    void EndVerification(bool Passed,bool Cancelled=false);
    EPBPublishPhase Publication=EPBPublishPhase::None;
    FPBSolution Run;
    int32 RunFrame=0, Cursor=0, LastAction=0;
    bool bRecheck=false, bNewStage=true;
    void FreeStep(double Dt);
    void TakePickup(APBTile* Tile);
    void EnterTile(APBTile* Tile, FIntPoint From, FIntPoint To, bool FromRoll);
    void StartTraversal(EPBPhase Mode,FVector Target,double Duration);
    void BeginArrival();
    void FinishFloor();
    void EnterFloor();
    void ChangeFloor();
    TFuture<FPBBoard> Incoming;
    int32 DestinationIndex=INDEX_NONE;
    bool bDestinationHard=false, bKeepEquipment=false, bLeftScreen=false;
    FVector ScreenEdgeNormal(bool Bottom) const;
    bool BelowScreen() const;
    bool bFellOffScreen=false;
    void SyncVisuals(float Dt);

    void ReadInput();
    void ShowFeedback(FString Message);
    APBTile* Under() const;
    UPROPERTY() TObjectPtr<APBRoom> Room;
    UPROPERTY() TObjectPtr<UPBInventory> Stock;
    UPROPERTY() TObjectPtr<USceneComponent> Shell;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Sockets;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Drums;
    float DrumSpeed[6]{};
    UPROPERTY() TObjectPtr<UStaticMesh> HatchMesh;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    EPBPhase State = EPBPhase::RideIn;
    FVector Pos = FVector::ZeroVector, Velocity = FVector::ZeroVector;
    FVector FromPos = FVector::ZeroVector, ToPos = FVector::ZeroVector;
    void AirStep(double Dt);
    bool WallRoll(FVector Contact,FVector Direction);
    FVector RollNormal=FVector::UpVector;
    bool AirPull=false;
    double LastHeight=0;
    FIntPoint LastSupport = FIntPoint::ZeroValue;
    FVector ExitVelocity = FVector::ZeroVector;
    FQuat Rotation = FQuat::Identity, BeforeRoll = FQuat::Identity;
    FQuat PlateAtContact=FQuat::Identity;
    int32 PivotFace=INDEX_NONE;
    FVector RollAxis = FVector::ZeroVector;
    double Time = 0., Remainder = 0., Progress = 0., Interval = 1.;
    double Yaw = -43., TargetYaw = -43., MessageUntil = 0.;
    FPBJellyMotion Jelly;
    FVector2D MouseDown = FVector2D::ZeroVector;
    bool bMouseHeld = false, bDragged = false, bReady = false, bGround = true, bInputConfigured = false;
    bool bTitle=false;
    FString LastFeedback;
};

