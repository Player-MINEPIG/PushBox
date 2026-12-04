#include "Player/PBBox.h"
#include "Boards/PBBoards.h"
#include "UI/PBHUD.h"
#include "Game/PBGameMode.h"
#include "Game/PBAudio.h"
#include "Rendering/PBModel.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    FVector Cardinal(FVector V)
    {
        return FVector(FMath::RoundToDouble(V.X), FMath::RoundToDouble(V.Y), FMath::RoundToDouble(V.Z));
    }
    FIntPoint Cell(FVector P) { return APBRoom::Grid(P * APBRoom::CellSize); }
    FVector Center(FIntPoint P,double Z=0.) { return FVector(P.X,P.Y,Z); }
    constexpr double Gravity=4.5;

    FVector RollPosition(FVector From,FVector To,FVector Normal,double Duration,double T)
    {
        const double Angle=UE_HALF_PI*FMath::SmoothStep(0.,1.,T);
        const double Sin=FMath::Sin(Angle),Cos=FMath::Cos(Angle);
        FVector P=From+(To-From)*(.5*(1.-Cos+Sin))+Normal*(.5*(Sin+Cos-1.));
        if (Normal.Z==0. && !FMath::IsNearlyZero(To.Z-From.Z))
            P.Z=FMath::Lerp(From.Z,To.Z,T)+.5*Gravity*Duration*Duration*T*(1.-T);
        return P;
    }
    // A quarter-turn about a grid axis leaves one axis shared by the two boxes.
    // The world and rotated face normals therefore cover all separating axes.
    bool RollClear(const APBRoom& Room,FVector From,FVector To,FVector Normal,FVector Axis,double Duration)
    {
        for (int I=0;I<=40;++I)
        {
            const double T=I/40.;
            const FVector CenterOfBox=RollPosition(From,To,Normal,Duration,T)+FVector(0,0,.5);
            const FQuat Q(Axis,UE_HALF_PI*FMath::SmoothStep(0.,1.,T));
            const FVector Axes[]={FVector::ForwardVector,FVector::RightVector,FVector::UpVector,
                                  Q.GetAxisX(),Q.GetAxisY(),Q.GetAxisZ()};
            const auto XY=Cell(CenterOfBox);
            const int Z=FMath::FloorToInt(CenterOfBox.Z);
            for (int X=XY.X-1;X<=XY.X+1;++X)
                for (int Y=XY.Y-1;Y<=XY.Y+1;++Y)
                    for (int H=Z;H<=Z+2;++H)
                    {
                        if (!Room.At({X,Y},H)) continue;
                        const double Half=H==0 ? .14 : .5;
                        const FVector Delta=CenterOfBox-FVector(X,Y,H-Half);
                        bool Separate=false;
                        for (const FVector& A:Axes)
                        {
                            const double Deck=.5*(FMath::Abs(A.X)+FMath::Abs(A.Y))+Half*FMath::Abs(A.Z);
                            const FVector Local=Q.UnrotateVector(A).GetAbs();
                            const double Cube=.5*(Local.X+Local.Y+Local.Z);
                            if (FMath::Abs(Delta.Dot(A))>=Deck+Cube-.001)
                            {
                                Separate=true;
                                break;
                            }
                        }
                        if (!Separate) return false;
                    }
        }
        return true;
    }

    FQuat MountPose(FVector Out,int32 Turns)
    {
        const FVector Axle=FMath::Abs(Out.Z)>.5 ? FVector::ForwardVector : FVector::CrossProduct(FVector::UpVector,Out);
        return FQuat(Out,Turns*UE_HALF_PI)*FRotationMatrix::MakeFromZX(Out,Axle).ToQuat();
    }
}

FVector APBBox::Normal(int32 Face)
{
    static const FVector Faces[] = {FVector::ForwardVector,FVector::BackwardVector,FVector::RightVector,FVector::LeftVector,FVector::UpVector,FVector::DownVector};
    return Faces[Face];
}

APBBox::APBBox()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("BoxOrigin"));
    Shell = CreateDefaultSubobject<USceneComponent>(TEXT("FlexibleShell"));
    Shell->SetupAttachment(RootComponent);
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Case"));
    Body->SetupAttachment(Shell);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Frame(TEXT("/Game/PushBox/Orbital/SM_PressureFrame.SM_PressureFrame"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cover(TEXT("/Game/PushBox/Orbital/SM_ServiceHatch.SM_ServiceHatch"));
    Body->SetStaticMesh(Frame.Object);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetBoundsScale(1.5f);
    HatchMesh = Cover.Object;
    for (int32 I=0; I<6; ++I)
    {
        const FVector Out = Normal(I);
        auto* Socket = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Socket%d"),I));
        Socket->SetupAttachment(Shell);
        Socket->SetRelativeLocation(Out*45.);
        Socket->SetRelativeRotation(MountPose(Out,0));
        Socket->SetStaticMesh(HatchMesh);
        Socket->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Socket->SetBoundsScale(2.f);
        Sockets.Add(Socket);
        auto* Drum=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Drum%d"),I));
        Drum->SetupAttachment(Socket);
        Drum->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Drum->SetBoundsScale(2.f);
        Drums.Add(Drum);
    }
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("BoardCamera"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetAbsolute(true,true,true);
    Camera->FieldOfView = 40.f;
    Camera->bConstrainAspectRatio = false;
    Camera->bOverrideAspectRatioAxisConstraint=true;
    Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
}

void APBBox::BeginPlay()
{
    Super::BeginPlay();
    GetGameInstance()->GetSubsystem<UPBAudio>()->StartScore(this);
    bTitle=UGameplayStatics::GetCurrentLevelName(this)==TEXT("Title");
    if (bTitle)
    {
        const FRotator View(-12.,-28.,0.);
        Camera->SetWorldLocationAndRotation(-View.Vector()*500.,View);
        GetDefault<UPBThruster>()->Dress(Sockets[4]);
        GetDefault<UPBRoller>()->Dress(Sockets[1]);
        GetDefault<UPBGyro>()->Dress(Sockets[2]);
        return;
    }
    for (TActorIterator<APBRoom> It(GetWorld()); It; ++It) { Room = *It; break; }
    const auto* Mode=GetWorld()->GetAuthGameMode<APBGameMode>();
    if (!Room || !Mode) return;
    auto* Boards=GetGameInstance()->GetSubsystem<UPBBoards>();
    Room->Campaign=Boards->CampaignFor(Mode->ActiveCampaign.LoadSynchronous());
    const FString Options=Mode->OptionsString;
    const int32 Index=UGameplayStatics::GetIntOption(Options,TEXT("PBIndex"),0);
    if (!Room->Campaign || !Room->Campaign->Floors.IsValidIndex(Index))
    {
        UE_LOG(LogTemp,Error,TEXT("Invalid campaign or board index %d"),Index);
        UGameplayStatics::OpenLevel(this,TEXT("/Game/PushBox/Maps/Title"));
        return;
    }
    Room->FloorId=Room->Campaign->Floors[Index].FloorId;
    Room->bHard=UGameplayStatics::GetIntOption(Options,TEXT("PBHard"),0)!=0;
    const bool Local=UGameplayStatics::HasOption(Options,TEXT("PBLocal"));
    const FString Path=UPBBoards::Official(Room->FloorId,Room->bHard);
    {
        Boards->Catalog(Room->Campaign);
        FPBBoard Data;
        if ((!Local && !UPBBoards::ReadFloor(Room->Campaign->Floors[Index],Room->bHard,Data)) || !Boards->Install(*Room,Local ? Boards->Playing : Data,Local))
        {
            UE_LOG(LogTemp,Error,TEXT("Cannot load board %s"),*Path);
            Boards->Notice=TEXT("关卡数据无效，无法进入");
            Boards->ReturnTo=EPBReturn::Library;
            UGameplayStatics::OpenLevel(this,TEXT("/Game/PushBox/Maps/Title"));
            return;
        }
    }
    if (!Room->IndexTiles()) return;
    Stock = Local ? NewObject<UPBInventory>(GetGameInstance()) : GetGameInstance()->GetSubsystem<UPBInventory>();
    EnterFloor();
    if (Local && UGameplayStatics::HasOption(Options,TEXT("PBPublish")))
        Publication=EPBPublishPhase::Recording;
    if (Local && UGameplayStatics::HasOption(Options,TEXT("PBVerify")) && Boards->Playing.Published())
    {
        bRecheck=true;
        Run=Boards->Playing.Solution;
        Publication=EPBPublishPhase::Verifying;
    }
    SyncVisuals(0.f);
}

void APBBox::EnterFloor()
{
    const bool Local=Room->bIndependent;
    LastFeedback.Reset();
    if (!Local)
    {
        const int32 Index=Room->Campaign->Floors.IndexOfByPredicate([this](const FPBChapter& F){return F.FloorId==Room->FloorId;});
        Room->bCustomBoard=Room->Campaign->Floors[Index].Override[Room->bHard].IsValid();
        Room->Title=FText::FromString(FString::Printf(TEXT("%02d  %s"),Index+1,*Room->Title.ToString()));
    }
    Stock->Arrive(*Room);
    if (Room->bLayered)
    {
        const FIntPoint Start=APBRoom::Grid(Room->StartTile->GetActorLocation());
        const bool Foreground=Room->At(Start+FIntPoint(-1,0),Room->StartHeight+1) ||
            Room->At(Start+FIntPoint(-1,0),Room->StartHeight+2) ||
            Room->At(Start+FIntPoint(0,1),Room->StartHeight+1) ||
            Room->At(Start+FIntPoint(0,1),Room->StartHeight+2);
        Yaw=TargetYaw=Foreground ? 137. : -43.;
    }

    if (!Local) Stock->RememberFloor(Room->FloorId);
    bReady = true;
    BeginArrival();
}

void APBBox::BeginArrival()
{
    const auto& Chapter=*Room->Campaign->Floors.FindByPredicate([this](const FPBChapter& F){return F.FloorId==Room->FloorId;});
    for (const auto& Pair:Room->MapTiles())
    {
        APBTile* Tile=Pair.Value;
        TArray<FPBGrant> Display;
        if (Tile==Room->StartTile && !Room->bIndependent) Display=Chapter.ArrivalGrants;
        if (Tile==Room->ExitTile && !Stock->HasReward(Room->FloorId)) Display=Chapter.ExitGrants;
        if (Tile->Pickup)
        {
            Tile->PickupId=FString::Printf(TEXT("%s/%d/%d/%d/%d/%s"),*Room->FloorId.ToString(),int32(Room->bHard),
                Pair.Key.X,Pair.Key.Y,Pair.Key.Z,*Tile->Pickup->GetPathName());
            if (Stock->Available(*Tile)) Display.AddDefaulted_GetRef().Module=Tile->Pickup;
        }
        if (Tile->Pickup || !Display.IsEmpty()) Tile->ShowRewards(Display);
    }
    LastSupport = APBRoom::Grid(Room->StartTile->GetActorLocation());
    LastHeight=Room->StartHeight;
    Pos = Center(LastSupport,LastHeight);
    AirPull=false;
    Velocity = FVector::ZeroVector;
    Jelly = FPBJellyMotion();
    Rotation = Stock->Orientation;
    bGround = true;
    State = EPBPhase::RideIn;
    Progress = 0.;
    Interval = .8;
    bFellOffScreen=false;
    DressFaces();
}

void APBBox::DressFaces(int32 PreviewFace,int32 PreviewItem,int32 PreviewTurns)
{
    const int32 Displaced=Stock->OnFace(PreviewFace);
    for (int32 I=0; I<6; ++I)
    {
        int32 Id=Stock->OnFace(I);
        if (PreviewFace!=INDEX_NONE)
        {
            if (I==PreviewFace) Id=PreviewItem;
            else if (PreviewItem!=INDEX_NONE && Id==PreviewItem) Id=Displaced;
        }
        const UPBModule* Spec = Id == INDEX_NONE ? nullptr : Stock->Items()[Id].Spec();
        const int32 Turns=Spec && Spec->IsA<UPBRoller>() ?
            (PreviewFace==I && PreviewTurns>=0 ? PreviewTurns : Stock->Items()[Id].MountTurns) : 0;
        Sockets[I]->SetRelativeRotation(MountPose(Normal(I),Turns));
        UStaticMesh* Drum=Spec && Spec->HousingMesh ? Spec->DrumMesh.Get() : nullptr;
        if (Drums[I]->GetStaticMesh()!=Drum)
        {
            Drums[I]->SetStaticMesh(Drum);
            Drums[I]->SetRelativeRotation(FQuat::Identity);
            DrumSpeed[I]=0.f;
        }
        if (Drum) Drums[I]->SetRelativeLocation(Spec->DrumOffset);
        if (Spec && Spec->FaceMesh) Spec->Dress(Sockets[I],true);
        else
        {
            Sockets[I]->EmptyOverrideMaterials();
            Sockets[I]->SetStaticMesh(HatchMesh);
        }
    }
}

void APBBox::Tick(float Dt)
{
    Super::Tick(Dt);
    if (bTitle)
    {
        ReadInput();
        Time+=Dt;
        const FRotator View=Camera->GetComponentRotation();
        SetActorLocation(View.RotateVector(FVector(0.,62.+7.*FMath::Sin(Time*.31),9.*FMath::Sin(Time*.62))));
        Shell->SetRelativeRotation(FRotator(14.*FMath::Sin(Time*.22),15.+Time*8.,9.*FMath::Cos(Time*.26)));
        return;
    }
    if (!bReady) return;
    if (Publication==EPBPublishPhase::Verifying)
    {
        auto* PC=Cast<APlayerController>(Controller);
        if (PC && PC->WasInputKeyJustPressed(EKeys::Escape)) EndVerification(false,true);
        else VerifyFrames();
        SyncVisuals(Dt);
        return;
    }
    ReadInput();
    if (auto* PC=Cast<APlayerController>(Controller))
        if (auto* HUD=Cast<APBHUD>(PC->GetHUD()); HUD && HUD->BlocksGameplay())
        {
            if (HUD->IsRefitting()) HUD->AdvanceRefit(*this,Dt);
            return;
        }
    Remainder += FMath::Min(double(Dt), .25)*GetGameInstance()->GetSubsystem<UPBBoards>()->PlayRate;
    while (Remainder >= FixedStep)
    {
        Remainder -= FixedStep;
        SimulateFrame();
        if (Publication==EPBPublishPhase::Recording && State==EPBPhase::Complete)
        {
            Run.FinishFrame=RunFrame;
            Publication=EPBPublishPhase::Verifying;
            ResetAttempt();
            break;
        }
    }
    if (State==EPBPhase::RideOut && bLeftScreen) ChangeFloor();
    SyncVisuals(Dt);
    // Defer both teleports until a frame has actually shown the empty edge.
    if (State==EPBPhase::RideOut && Progress>=1.) bLeftScreen=true;
    bFellOffScreen=State==EPBPhase::Free && !bGround && Pos.Z<0. && Velocity.Z<0. && BelowScreen();
}

void APBBox::SimulateFrame()
{
    if (Publication==EPBPublishPhase::Recording || Publication==EPBPublishPhase::Verifying) ++RunFrame;
    const FVector Before=Pos;
    Step(FixedStep);
    if (State==EPBPhase::Free && bGround && Under()==Room->ExitTile && Room->ExitUnlocked()) FinishFloor();
    if (State!=EPBPhase::RideIn && (Pos-Before).SizeSquared()<1.)
        Jelly.Advance((Pos-Before)*(APBRoom::CellSize/FixedStep),bGround && Pos.Equals(Before,.000001),FixedStep);
}

APBTile* APBBox::Under() const { return Room ? Room->At(Cell(Pos),FMath::RoundToInt(Pos.Z)) : nullptr; }
bool APBBox::Settled() const { return State == EPBPhase::Free && bGround && Velocity.IsNearlyZero() && Pos.Equals(Center(Cell(Pos),FMath::RoundToDouble(Pos.Z)), .0001); }
bool APBBox::CanRefit() const
{
    APBTile* Tile = Under();
    return Settled() && Tile && (Tile == Room->StartTile || Tile->Surface->bWorkshop);
}

void APBBox::Fit(int32 Id,int32 Face)
{
    if (CanRefit() && Stock->Fit(Id,Face))
    {
        Accepted(EPBOperation::Fit,Id,Face);
        DressFaces();
        UPBAudio::Cue(this,TEXT("Select"));
    }
}

void APBBox::ShowFeedback(FString Message)
{
    LastFeedback = MoveTemp(Message);
    MessageUntil = Time + 1.8;
}

double APBBox::CooldownLeft(int32 Id) const
{
    return Stock && Stock->Items().IsValidIndex(Id) ? FMath::Max(0.,Stock->Items()[Id].ReadyAt-Time) : 0.;
}

void APBBox::Fire(int32 Id)
{
    if (State != EPBPhase::Free || !Stock || !Stock->Items().IsValidIndex(Id)) return;
    const auto& Item = Stock->Items()[Id];
    if (Item.Face < 0)
    {
        ShowFeedback(Item.Spec()->Label.ToString()+TEXT("仍在库存 · 在起点或改装地块安装"));
        return;
    }
    if (CooldownLeft(Id)>0.) return;
    const auto* Spec = Item.Spec();
    const bool WasSettled=Settled();
    if (Spec->Activate(this,Cardinal(Rotation.RotateVector(Normal(Item.Face)))))
    {
        Stock->SetReadyAt(Id,Time+Spec->Cooldown);
        // A blocked roller or gyro consumes cooldown but produces no movement.
        if (!(Spec->IsA<UPBRoller>() || Spec->IsA<UPBGyro>()) || State!=EPBPhase::Free)
            Accepted(EPBOperation::Fire,Id,0,WasSettled);
    }
    else
        ShowFeedback(TEXT("当前朝向或地面无法执行这个动作"));
}

bool APBBox::ApplyGridImpulse(FVector Impulse)
{
    if (State != EPBPhase::Free) return false;
    if (bGround) Impulse.Z = FMath::Max(0.,Impulse.Z);
    if (Impulse.IsNearlyZero()) return false;
    // A downward nozzle launches once per takeoff. Side jets remain available in flight.
    if (Impulse.Z>0.)
    {
        if (!bGround) return false;
        Impulse.Z*=1.2;
    }
    AirPull=false;
    Velocity += Impulse;
    if (Velocity.Z > 0.) bGround = false;
    UPBAudio::Cue(this,TEXT("Thrust"));
    return true;
}

void APBBox::Brake()
{
    if (State == EPBPhase::Free) { Velocity.X = 0.; Velocity.Y = 0.; }
}

void APBBox::StartTraversal(EPBPhase Mode,FVector Target,double Duration)
{
    State = Mode;
    FromPos = Pos;
    ToPos = Target;
    Progress = 0.;
    Interval = Duration;
    Velocity = FVector::ZeroVector;
    if (Mode==EPBPhase::Roll) UPBAudio::Cue(this,TEXT("Roll"));
    else if (Mode==EPBPhase::Vault) UPBAudio::Cue(this,TEXT("Vault"));
    else if (Mode==EPBPhase::Pivot) UPBAudio::Cue(this,TEXT("Pivot"));
}

bool APBBox::DriveRoller(FVector Outward)
{
    if (State!=EPBPhase::Free) return false;
    for (int32 Face=0; Face<6; ++Face)
        if (FVector::DotProduct(FaceNormal(Face),Outward)>.99)
        {
            for (const FVector& Axis:{FVector::ForwardVector,FVector::RightVector,FVector::UpVector})
                if (Room->Blocked(Pos+Axis) && Room->Blocked(Pos-Axis))
                {
                    ShowFeedback(TEXT("两侧夹住，无法翻滚 · 先移到开阔处"));
                    return true;
                }
            DrumSpeed[Face]=840.f;
            const int32 Id=Stock->OnFace(Face);
            if (Id==INDEX_NONE) return false;
            const FVector Dir=RollerDirection(Face,Stock->Items()[Id].MountTurns);
            if (!(Outward.Z<-.99 ? RollOneCell(Dir) : WallRoll(Outward,Dir)))
            {
                ShowFeedback(TEXT("滚筒空转 · 需要贴地或贴墙，箭头方向需留出空间"));
                return true;
            }
            break;
        }
    return true;
}

FVector APBBox::RollerDirection(int32 Face,int32 Turns) const
{
    return Cardinal(Rotation.RotateVector(MountPose(Normal(Face),Turns).GetAxisY()));
}

FString APBBox::RollerHeading(int32 Face,int32 Turns) const
{
    const FVector Dir=RollerDirection(Face,Turns);
    for (int32 I=0; I<6; ++I)
        if (FVector::DotProduct(FaceNormal(I),Dir)>.99) return FaceName(I);
    return {};
}

void APBBox::AlignRoller(int32 Id,int32 Turns)
{
    if (CanRefit() && Stock->Items().IsValidIndex(Id) && Stock->Items()[Id].Spec()->IsA<UPBRoller>())
    {
        Stock->Align(Id,Turns);
        Accepted(EPBOperation::Align,Id,Stock->Items()[Id].MountTurns);
        DressFaces();
    }
}

bool APBBox::WallRoll(FVector Contact,FVector Dir)
{
    if (FMath::Abs(Contact.Z)>.01 || !Room || !Room->Blocked(Pos+Contact)) return false;
    const FVector Base=Center(Cell(Pos),Pos.Z);
    if (!Pos.Equals(Base,.08)) return false;
    // The roller drives one quarter-turn. Gravity acts during contact and
    // continues from the release velocity. A supporting deck arrests a sideways fall.
    constexpr double Duration=.32;
    const double Launch=Dir.Z/Duration+FMath::Max(0.,Dir.Z)*Gravity*Duration*.5;
    const double Initial=Launch+(bGround ? 0. : Velocity.Z);
    FVector End=Base+Dir;
    End.Z=Base.Z+Initial*Duration-.5*Gravity*Duration*Duration;
    if (bGround && Dir.Z==0. && Room->At(Cell(End),FMath::RoundToInt(Base.Z))) End.Z=Base.Z;
    if (!RollClear(*Room,Base,End,-Contact,FVector::CrossProduct(-Contact,Dir),Duration)) return false;
    Pos=Base;
    BeforeRoll=Rotation;
    RollNormal=-Contact;
    RollAxis=FVector::CrossProduct(RollNormal,Dir);
    AirPull=false;
    ExitVelocity=FVector(0,0,Initial-Gravity*Duration);
    StartTraversal(EPBPhase::Roll,End,Duration);
    return true;
}

bool APBBox::RollOneCell(FVector Dir)
{
    if (!Settled() || !Under() || !FMath::IsNearlyZero(Dir.Z)) return false;
    BeforeRoll = Rotation;
    if (!RollClear(*Room,Pos,Pos+Dir,FVector::UpVector,FVector::CrossProduct(FVector::UpVector,Dir),.32)) return false;
    RollNormal=FVector::UpVector;
    RollAxis = FVector::CrossProduct(FVector::UpVector,Dir);
    StartTraversal(EPBPhase::Roll,Pos+Dir,.32);
    return true;
}

bool APBBox::Pivot(FVector Outward)
{
    if (!Settled() || !Under()) return false;
    if (Room->bSealGyro)
    {
        ShowFeedback(TEXT("本层封印回转盘"));
        return true;
    }
    if (Outward.Z>-.99 || !Under()->Surface->bGrip)
    {
        ShowFeedback(TEXT("回转盘要贴住可抓地的甲板"));
        return true;
    }
    if (!Room->EngageSocket(Under()))
    {
        ShowFeedback(Under()->bTurnSocket ? TEXT("转座本次已用 · 离开再进入") : TEXT("回转盘需要螺旋转座"));
        return true;
    }
    BeforeRoll = Rotation;
    RollAxis=-Outward*Under()->Surface->TurnSign();
    for (int32 Face=0;Face<6;++Face)
        if (FVector::DotProduct(FaceNormal(Face),Outward)>.99)
        {
            PivotFace=Face;
            PlateAtContact=Drums[Face]->GetRelativeRotation().Quaternion();
            break;
        }
    StartTraversal(EPBPhase::Pivot,Pos,.22);
    return true;
}

bool APBBox::PullToAnchor(FVector Outward)
{
    if ((bGround && !Settled()) || !FMath::IsNearlyZero(Outward.Z)) return false;
    const int32 Limit=FMath::CeilToInt(Room->BoardSpan/APBRoom::CellSize);
    for (int32 Distance=1;Distance<=Limit;++Distance)
    {
        const int32 H=FMath::FloorToInt(Pos.Z+.001);
        const FVector Target=Center(Cell(Pos+Outward*Distance),H);
        if (Room->Blocked(Target)) break;
        auto* Tile=Room->At(Cell(Target),H);
        if (!Tile) continue;
        if (Distance==1 || Tile->Surface->Trait!=EPBDeckTrait::Anchor) break;
        const double Duration=.32+.075*Distance;
        const double Rise=bGround ? .8 : Gravity*Duration*Duration/8.;
        if (!Room->ClearArc(Pos,Target,Rise)) break;
        if (!bGround)
        {
            Velocity=(Target-Pos)/Duration+FVector::UpVector*(Gravity*Duration*.5);
            AirPull=true;
        }
        else StartTraversal(EPBPhase::Vault,Target,Duration);
        return true;
    }
    ShowFeedback(TEXT("磁引器需要隔空正对磁锚 U"));
    return false;
}

bool APBBox::Vault(FVector Outward)
{
    if (!Settled() || Outward.Z != 0. || Room->At(Cell(Pos+Outward),FMath::RoundToInt(Pos.Z))) return false;
    if (!Room->CanEnter(Room->At(Cell(Pos+Outward*2.),FMath::RoundToInt(Pos.Z)))) return false;
    if (!Room->ClearArc(Pos,Pos+Outward*2.,.8)) return false;
    StartTraversal(EPBPhase::Vault,Pos+Outward*2.,.46);
    return true;
}

void APBBox::TakePickup(APBTile* Tile)
{
    const FString Name=Stock->Pickup(*Tile);
    if (Name.IsEmpty()) return;
    Tile->ClearRewards();
    if (Tile==Room->ExitTile && !Stock->HasReward(Room->FloorId))
        for (const auto& F:Room->Campaign->Floors)
            if (F.FloorId==Room->FloorId) Tile->ShowRewards(F.ExitGrants);
    ShowFeedback(TEXT("拾取 ")+Name+TEXT(" · 在起点或改装地块安装"));
    UPBAudio::Cue(this,TEXT("Salvage"));
}

void APBBox::EnterTile(APBTile* Tile,FIntPoint From,FIntPoint To,bool FromRoll)
{
    if (!Tile) { bGround = false; return; }
    if (!Room->CanEnter(Tile))
    {
        if (FromRoll) Rotation = BeforeRoll;
        StartTraversal(EPBPhase::Return,Center(From,LastHeight),.29);
        ShowFeedback(TEXT("通路已锁 · 检查门色或熔断格"));
        return;
    }
    const FVector Dir = (Center(To)-Center(From)).GetSafeNormal();
    const auto* Surface = Tile->Surface.Get();
    if (Surface->Trait==EPBDeckTrait::Brake && !Velocity.IsNearlyZero())
    {
        TakePickup(Tile);
        Room->EnterCircuit(Tile,FromRoll);
        StartTraversal(EPBPhase::Return,Center(To,Pos.Z),.16);
        return;
    }
    if (Surface->PassageSpeed > 0.f)
    {
        const FVector Travel = Velocity.IsNearlyZero() ? Dir : Velocity;
        const FIntPoint Axis = FMath::Abs(Travel.X) >= FMath::Abs(Travel.Y)
            ? FIntPoint(FMath::Sign(Travel.X),0) : FIntPoint(0,FMath::Sign(Travel.Y));
        const FVector Forward = Center(Axis);
        const double Speed = FVector::DotProduct(Velocity,Forward);
        if (FromRoll || Speed < Surface->PassageSpeed)
        {
            if (FromRoll) Rotation = BeforeRoll;
            StartTraversal(EPBPhase::Return,Center(From,LastHeight),.29);
            ShowFeedback(TEXT("被弹回了 · 保留余速再点火"));
            return;
        }
        TakePickup(Tile);
        Room->EnterCircuit(Tile,FromRoll);
        ExitVelocity = Forward*Surface->ReleaseSpeed;
        StartTraversal(EPBPhase::Cross,Center(To,Pos.Z)+Forward*.501,.30);
        return;
    }
    TakePickup(Tile);
    Room->EnterCircuit(Tile,FromRoll);
    if (Tile==Room->ExitTile && !Room->ExitUnlocked()) ShowFeedback(TEXT("电梯锁定 · 先在剩余星标上停稳"));
    Surface->OnEntered(this,Dir);
}

void APBBox::AirStep(double Dt)
{
    const FVector Before=Pos;
    const FVector Old=Velocity;
    if (!AirPull)
    {
        const FVector Side=Old.GetSafeNormal2D()*FMath::Max(0.,Old.Size2D()-4.5*Dt);
        Velocity.X=Side.X;
        Velocity.Y=Side.Y;
    }
    Velocity.Z-=Gravity*Dt;
    const FVector Next=Pos+(Old+Velocity)*(.5*Dt);
    for (int Axis=0;Axis<2;++Axis)
    {
        Pos[Axis]=Next[Axis];
        FVector Leading=Pos;
        Leading[Axis]+=.44*FMath::Sign(Next[Axis]-Before[Axis]);
        if (Room->Blocked(Leading))
        {
            Pos[Axis]=FMath::RoundToDouble(Before[Axis]);
            Velocity[Axis]=0.;
            AirPull=false;
        }
    }
    if (Next.Z>Before.Z && Room->Blocked(FVector(Pos.X,Pos.Y,Next.Z)))
    {
        Velocity.Z=0.;
        AirPull=false;
        return;
    }
    Pos.Z=Next.Z;
    const int32 H=FMath::FloorToInt(Before.Z+.00001);
    auto* Tile=Room->At(Cell(Pos),H);
    if (!Tile || Pos.Z>H || Velocity.Z>0.) return;
    Pos.Z=H;
    if (AirPull) Velocity=FVector::ZeroVector;
    AirPull=false;
    Velocity.Z=0.;
    bGround=true;
    if (Cell(Pos)!=LastSupport || H!=LastHeight || Tile->Surface->PassageSpeed>0.f)
        EnterTile(Tile,LastSupport,Cell(Pos),false);
    else Tile->Surface->OnEntered(this,FVector::DownVector);
}

void APBBox::FreeStep(double Dt)
{
    const FIntPoint Previous = Cell(Pos);
    APBTile* Tile = Under();
    if (bGround && !Tile) bGround = false;
    if (bGround)
    {
        LastSupport = Previous;
        LastHeight=Pos.Z;
        const FVector Old = Velocity;
        const double Speed = Velocity.Size2D();
        const double NewSpeed = FMath::Max(0.,Speed - Tile->Surface->Friction*Dt);
        Velocity = Old.GetSafeNormal2D()*NewSpeed;
        Pos += (Old+Velocity)*(.5*Dt);
        if (Room->Blocked(Pos+Old.GetSafeNormal2D()*.44))
        {
            Pos=Center(Previous,LastHeight);
            Velocity=FVector::ZeroVector;
            return;
        }
        if (Cell(Pos)!=Previous)
        {
            EnterTile(Under(),Previous,Cell(Pos),false);
            if (State != EPBPhase::Free || !bGround) return;
        }
        if (NewSpeed == 0.)
        {
            const FVector Target = Center(Cell(Pos),FMath::RoundToDouble(Pos.Z));
            if (!Pos.Equals(Target,.006)) Pos = FMath::VInterpConstantTo(Pos,Target,Dt,3.);
            else Pos = Target;
        }
    }
    else
    {
        AirStep(Dt);
        if (bFellOffScreen)
        {
            if (Publication==EPBPublishPhase::Recording)
            {
                Restart();
                ShowFeedback(TEXT("已从起点重新录制"));
                return;
            }
            Room->ResetCircuit();
            LastSupport=APBRoom::Grid(Room->StartTile->GetActorLocation());
            AirPull=false;
            Pos=Center(LastSupport,Room->StartHeight)+FVector(0,0,3.4);
            Velocity=FVector::ZeroVector;
            State=EPBPhase::DropIn;
            return;
        }
    }
    if (Settled()) Room->DockCircuit(Under());
}

void APBBox::FinishFloor()
{
    State=EPBPhase::Complete;
    Velocity=FVector::ZeroVector;
    Pos=Room->ExitTile->GetActorLocation()/Room->CellSize;
    Stock->Orientation=Rotation;
    const FString Reward=Stock->CollectExit(*Room);
    Room->ExitTile->ClearRewards();
    LastFeedback=Reward.IsEmpty() ? FString() : TEXT("已回收 ")+Reward;
    MessageUntil=TNumericLimits<double>::Max();
    UPBAudio::Cue(this,Reward.IsEmpty() ? TEXT("Select") : TEXT("Salvage"));
}

int32 APBBox::Destination(bool Next) const
{
    const auto& Floors=Room->Campaign->Floors;
    const FName Id=!Next && Room->bHard ? Stock->RememberedFloor(false) : Room->FloorId;
    int32 Index=Floors.IndexOfByPredicate([Id](const FPBChapter& F){return F.FloorId==Id;});
    if (Next) return Room->NextFloorIndex();
    if (Room->bHard && !Stock->CanPlay(*Room->Campaign,Index,false))
        Index=Stock->LastPlayableNormal(*Room->Campaign);
    return Index;
}

bool APBBox::Depart(int32 Index,bool Hard,bool KeepEquipment)
{
    if (State!=EPBPhase::Complete || Room->bIndependent || !Stock->CanPlay(*Room->Campaign,Index,Hard)) return false;
    DestinationIndex=Index;
    bDestinationHard=Hard;
    bKeepEquipment=KeepEquipment;
    Incoming=Async(EAsyncExecution::ThreadPool,[Floor=Room->Campaign->Floors[Index],Hard]()
    {
        FPBBoard Board;
        if (!UPBBoards::ReadFloor(Floor,Hard,Board)) return FPBBoard{};
        return Board;
    });
    State=EPBPhase::RideOut;
    Progress=0.;
    Interval=.95;
    bLeftScreen=false;
    UPBAudio::Cue(this,TEXT("Lift"));
    return true;
}

void APBBox::ChangeFloor()
{
    if (!Incoming.IsReady()) return;
    auto* Boards=GetGameInstance()->GetSubsystem<UPBBoards>();
    if (!Boards->Install(*Room,Incoming.Get(),false))
    {
        Room->ExitTile->SetActorLocation(Pos*100.);
        LastFeedback=TEXT("无法读取目标关卡，请重新选择");
        State=EPBPhase::Complete;
        return;
    }
    Room->FloorId=Room->Campaign->Floors[DestinationIndex].FloorId;
    Room->bHard=bDestinationHard;
    if (!Room->IndexTiles())
    {
        bReady=false;
        UGameplayStatics::OpenLevel(this,TEXT("/Game/PushBox/Maps/Title"));
        return;
    }
    if (!bKeepEquipment) Stock->PrepareSelection();
    Yaw=TargetYaw=-43.;
    FMemory::Memzero(DrumSpeed);
    EnterFloor();
}

void APBBox::Step(double Dt)
{
    Time += Dt;
    if (MessageUntil < Time) LastFeedback.Reset();
    if (State == EPBPhase::Complete) return;
    if (State == EPBPhase::DropIn)
    {
        Pos.Z += Velocity.Z*Dt - .5*4.5*Dt*Dt;
        Velocity.Z -= 4.5*Dt;
        if (Pos.Z<=Room->StartHeight)
        {
            Pos.Z=Room->StartHeight; Velocity.Z=0.;
            bGround=true;
            State=EPBPhase::Free;
            Under()->Surface->OnEntered(this,FVector::DownVector);
        }
        return;
    }
    if (State == EPBPhase::Free) { FreeStep(Dt); return; }
    Progress = FMath::Min(1.,Progress + Dt/Interval);
    const double Alpha = FMath::SmoothStep(0.,1.,Progress);
    if (State == EPBPhase::RideIn || State == EPBPhase::RideOut)
    {
        const bool Arrival = State == EPBPhase::RideIn;
        if (Progress>=1. && Arrival)
        {
            State=EPBPhase::Free;
            Room->StartTile->SetActorLocation(Pos*100.);
            Room->StartTile->ClearRewards();
            TakePickup(Room->StartTile);
        }
        return;
    }
    const FVector Dir = ToPos-FromPos;
    if (State == EPBPhase::Roll)
    {
        const double Angle = UE_HALF_PI * Alpha;
        Pos=RollPosition(FromPos,ToPos,RollNormal,Interval,Progress);
        Rotation = FQuat(RollAxis,Angle)*BeforeRoll;
    }
    else if (State == EPBPhase::Pivot)
    {
        Rotation=FQuat(RollAxis,UE_HALF_PI*Alpha)*BeforeRoll;
        // The friction plate stays planted while the bearing and box turn above it.
        if (PivotFace!=INDEX_NONE)
            Drums[PivotFace]->SetRelativeRotation(PlateAtContact*FQuat(FVector::UpVector,RollAxis.Z*UE_HALF_PI*Alpha));
    }
    else
    {
        Pos = FMath::Lerp(FromPos,ToPos,Alpha);
        if (State == EPBPhase::Vault) Pos.Z += 3.2*Alpha*(1.-Alpha);
    }
    if (Progress < 1.) return;
    const EPBPhase Finished = State;
    Pos = ToPos;
    State = EPBPhase::Free;
    if (Finished == EPBPhase::Vault) EnterTile(Under(),Cell(FromPos),Cell(Pos),false);
    if (Finished == EPBPhase::Pivot) Rotation.Normalize();
    if (Finished == EPBPhase::Roll)
    {
        Rotation.Normalize();
        if (RollNormal.Z==0.)
        {
            bGround=Under() && FMath::IsNearlyEqual(Pos.Z,FMath::RoundToDouble(Pos.Z),.001) && ExitVelocity.Z<=0.;
            Velocity=bGround ? FVector::ZeroVector : ExitVelocity;
        }
        if (bGround) EnterTile(Under(),Cell(FromPos),Cell(Pos),true);
    }
    if (Finished == EPBPhase::Cross)
    {
        Velocity = ExitVelocity;
        if (auto* Tile=Under())
        {
            if (Room->CanEnter(Tile)) TakePickup(Tile);
            Tile->Surface->OnEntered(this,Dir.GetSafeNormal2D());
        }
    }
}

void APBBox::Restart()
{
    if (!bReady || State == EPBPhase::RideOut || State == EPBPhase::Complete) return;
    if (Publication==EPBPublishPhase::Recording) Run=FPBSolution();
    ResetAttempt();
}

void APBBox::ResetAttempt()
{
    if (Publication!=EPBPublishPhase::None)
    {
        RunFrame=Cursor=LastAction=0;
        Time=Remainder=0.;
        bNewStage=true;
    }
    Stock->RestoreEntry();
    Room->ResetCircuit();
    LastFeedback.Reset();
    BeginArrival();
}

void APBBox::TurnCamera(int32 Steps) { TargetYaw += 90.*Steps; }

int32 APBBox::FaceForScreen(EPBScreenSide Side) const
{
    FVector Direction=Side==EPBScreenSide::Down ? FVector::DownVector : FVector::UpVector;
    if (Side==EPBScreenSide::Left || Side==EPBScreenSide::Right)
    {
        const FVector Eye=Camera->GetComponentLocation()-GetActorLocation();
        const FVector NearX(Eye.X>=0 ? 1 : -1,0,0);
        const FVector NearY(0,Eye.Y>=0 ? 1 : -1,0);
        const bool XOnLeft=FVector::DotProduct(NearX-NearY,Camera->GetRightVector())<0;
        Direction=(XOnLeft==(Side==EPBScreenSide::Left)) ? NearX : NearY;
    }
    // Switch all four slots together when a roll passes its midpoint.
    const FQuat Facing=State!=EPBPhase::Roll ? Rotation :
        (Progress<.5 ? BeforeRoll : FQuat(RollAxis,UE_HALF_PI)*BeforeRoll);
    int32 Closest=0;
    for (int32 I=1;I<6;++I)
        if (FVector::DotProduct(Facing.RotateVector(Normal(I)-Normal(Closest)),Direction)>0)
            Closest=I;
    return Closest;
}

void APBBox::FireDirection(EPBScreenSide Side)
{
    if (Stock) Fire(Stock->OnFace(FaceForScreen(Side)));
}

const UPBSurface* APBBox::SurfaceHere() const
{
    const APBTile* Tile=TileHere();
    return Tile ? Tile->Surface.Get() : nullptr;
}

const TCHAR* APBBox::DirectionName(int32 Axis)
{
    static const TCHAR* Names[]={TEXT("东"),TEXT("西"),TEXT("南"),TEXT("北"),TEXT("上"),TEXT("下")};
    return Names[Axis];
}

void APBBox::SyncVisuals(float Dt)
{
    Yaw = FMath::FInterpTo(Yaw,TargetYaw,Dt,10.);
    int32 Width=1280,Height=720;
    if (auto* PC=Cast<APlayerController>(Controller)) PC->GetViewportSize(Width,Height);
    const double Aspect = Height>0 && Width>0 ? double(Width)/Height : 1.78;
    double Distance = FMath::Max(690.,Room->BoardSpan*FMath::Max(2.05,Aspect*1.12));
    const FRotator View(-40.,Yaw,0.);
    FVector Target = Room->BoardCenter+FVector(0,0,24);
    if (Room->bLayered)
    {
        // Fit the visible deck corners in perspective, reserving room for the HUD.
        // Use the indexed cells so the moving lift cannot drag the camera with it.
        const double SY=FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView*.5))/Camera->AspectRatio;
        const FVector2D Limit(SY*Aspect*.78,SY*.74);
        FVector2D Plus(-BIG_NUMBER,-BIG_NUMBER),Minus=Plus;
        for (const auto& Pair:Room->MapTiles())
        {
            const FVector BaseCell=FVector(Pair.Key)*Room->CellSize-Target;
            for (int I=0;I<8;++I)
            {
                const double Top=Pair.Value==Room->StartTile ? 240. : 105.;
                const FVector V=View.UnrotateVector(BaseCell+FVector(I&1 ? 50 : -50,I&2 ? 50 : -50,
                    I&4 ? Top : (Pair.Key.Z ? -100. : -26.)));
                Plus.X=FMath::Max(Plus.X,V.Y-Limit.X*V.X);
                Minus.X=FMath::Max(Minus.X,-V.Y-Limit.X*V.X);
                Plus.Y=FMath::Max(Plus.Y,V.Z-Limit.Y*V.X);
                Minus.Y=FMath::Max(Minus.Y,-V.Z-Limit.Y*V.X);
            }
        }
        const FVector2D Shift=(Plus-Minus)*.5;
        Target+=View.RotateVector(FVector(0,Shift.X,Shift.Y));
        Distance=FMath::Max(690.,FMath::Max((Plus.X+Minus.X)/Limit.X,(Plus.Y+Minus.Y)/Limit.Y)*.5);
    }
    Camera->SetWorldLocationAndRotation(Target-View.Vector()*Distance,View);

    FVector Base=Pos*100.;
    if (State==EPBPhase::RideIn || State==EPBPhase::RideOut)
    {
        const bool Arrival=State==EPBPhase::RideIn;
        const FVector EdgeNormal=ScreenEdgeNormal(Arrival);
        // Include the platform, mounted parts and floating rewards beyond the edge.
        const double Travel=(145.-FVector::DotProduct(Base-Camera->GetComponentLocation(),EdgeNormal))/EdgeNormal.Z;
        const double Alpha=FMath::SmoothStep(0.,1.,Progress);
        Base.Z+=Travel*(Arrival ? 1.-Alpha : Alpha);
        (Arrival ? Room->StartTile : Room->ExitTile)->SetActorLocation(Base);
    }
    const FVector World=Base+FVector(0,0,45.);
    SetActorLocation(World);
    Shell->SetRelativeRotation(Rotation);
    const FVector4 Bend(Jelly.Crown,World.Z);
    Body->SetCustomPrimitiveDataVector4(0,Bend);
    for (int32 I=0;I<Sockets.Num();++I)
    {
        Sockets[I]->SetCustomPrimitiveDataVector4(0,Bend);
        if (!Drums[I]->GetStaticMesh()) continue;
        Drums[I]->SetCustomPrimitiveDataVector4(0,Bend);
        if (DrumSpeed[I]<=0.f) continue;
        constexpr float Deceleration=1400.f;
        const float StepTime=FMath::Min(Dt,DrumSpeed[I]/Deceleration);
        const float Degrees=StepTime*(DrumSpeed[I]-.5f*Deceleration*StepTime);
        Drums[I]->AddLocalRotation(FQuat(FVector::ForwardVector,FMath::DegreesToRadians(Degrees)));
        DrumSpeed[I]=FMath::Max(0.f,DrumSpeed[I]-Dt*Deceleration);
    }
}

FVector APBBox::ScreenEdgeNormal(bool Bottom) const
{
    // MaintainYFOV derives the vertical field from the camera's reference aspect.
    const double Slope=FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView*.5))/Camera->AspectRatio;
    return (Camera->GetUpVector()*(Bottom ? -1. : 1.)-Camera->GetForwardVector()*Slope).GetSafeNormal();
}

bool APBBox::BelowScreen() const
{
    FBox Bounds=Body->Bounds.GetBox();
    for (const auto& Socket:Sockets) Bounds+=Socket->Bounds.GetBox();
    for (const auto& Drum:Drums)
        if (Drum->GetStaticMesh()) Bounds+=Drum->Bounds.GetBox();
    const FVector NormalOut=ScreenEdgeNormal(true);
    const double Depth=FVector::DotProduct(Bounds.GetCenter()-Camera->GetComponentLocation(),NormalOut);
    return Depth>FVector::DotProduct(Bounds.GetExtent(),NormalOut.GetAbs());
}

FString APBBox::FaceName(int32 LocalFace) const
{
    if (LocalFace<0) return TEXT("库存");
    const FVector Out = Cardinal(Rotation.RotateVector(Normal(LocalFace)));
    for (int32 I=0;I<6;++I) if (Out.Equals(Normal(I),.2)) return DirectionName(I);
    return TEXT("…");
}

int32 APBBox::FaceHit(FVector Origin,FVector Ray,double* HitDistance) const
{
    const FVector O = Rotation.UnrotateVector(Jelly.Unbend(Origin - GetActorLocation()));
    const FVector D = Rotation.UnrotateVector(Jelly.UnbendDirection(Ray));
    return LocalFaceHit(O,D,HitDistance);
}

int32 APBBox::LocalFaceHit(FVector O,FVector D,double* HitDistance)
{
    double Best = TNumericLimits<double>::Max();
    int32 Face = INDEX_NONE;
    for (int32 I=0;I<6;++I)
    {
        const FVector N=Normal(I);
        const double Facing = FVector::DotProduct(D,N);
        if (Facing >= -UE_SMALL_NUMBER) continue;
        const double T = (45.-FVector::DotProduct(O,N))/Facing;
        if (T>=0. && T<Best && (O+D*T).GetAbsMax()<=45.001) { Best=T; Face=I; }
    }
    if (HitDistance && Face!=INDEX_NONE) *HitDistance=Best;
    return Face;
}

void APBBox::ReadInput()
{
    auto* PC = Cast<APlayerController>(Controller);
    if (!PC) return;
    if (!bInputConfigured)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Mode);
        PC->bShowMouseCursor = true;
        bInputConfigured = true;
    }
    auto* HUD = Cast<APBHUD>(PC->GetHUD());
    if (HUD && HUD->IsRefitting())
    {
        bMouseHeld=false;
        HUD->ReadRefitInput(*PC,*this);
        return;
    }
    if (!bTitle && State==EPBPhase::RideOut) { bMouseHeld=false; return; }
    if (HUD && ((!bTitle && State!=EPBPhase::Complete) || HUD->BlocksGameplay()) &&
        (PC->WasInputKeyJustPressed(EKeys::Tab) || PC->WasInputKeyJustPressed(EKeys::Escape))) HUD->Back();
    if (HUD && HUD->PaintInput(*PC)) { bMouseHeld=false; return; }
    const bool bModal=bTitle || State==EPBPhase::Complete || (HUD && HUD->BlocksGameplay());
    if (!bModal)
    {
        if (PC->WasInputKeyJustPressed(EKeys::Q)) TurnCamera(1);
        if (PC->WasInputKeyJustPressed(EKeys::E)) TurnCamera(-1);
        if (PC->WasInputKeyJustPressed(EKeys::R)) Restart();
        if (PC->WasInputKeyJustPressed(EKeys::SpaceBar))
            for (int32 F=0;F<6;++F)
                if (FaceNormal(F).Z<-.99)
                {
                    const int32 Id=Stock->OnFace(F);
                    if (Id!=INDEX_NONE && Stock->Items()[Id].Spec()->IsA<UPBThruster>()) Fire(Id);
                }
        static const FKey Directions[]={EKeys::W,EKeys::A,EKeys::S,EKeys::D};
        for (int32 I=0;I<4;++I)
            if (PC->WasInputKeyJustPressed(Directions[I])) FireDirection(static_cast<EPBScreenSide>(I));
    }
    if (HUD && PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) HUD->Scroll(-1);
    if (HUD && PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) HUD->Scroll(1);
    float X=0,Y=0;
    if (!PC->GetMousePosition(X,Y)) { bMouseHeld=false; return; }
    const FVector2D Here(X,Y);
    if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        bMouseHeld=true; bDragged=false; MouseDown=Here;
    }
    if (bMouseHeld && !bDragged && (Here-MouseDown).Size()>32.)
    {
        if (!bModal && FMath::Abs(Here.X-MouseDown.X)>32. && !(HUD && HUD->PullArchive(MouseDown,*this)))
            TurnCamera(Here.X>MouseDown.X ? -1 : 1);
        bDragged=true;
    }
    if (PC->WasInputKeyJustReleased(EKeys::LeftMouseButton) && bMouseHeld)
    {
        bMouseHeld=false;
        if (!bDragged && HUD) HUD->Click(Here,*this);
    }
}

