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
    Room->Campaign=Mode->ActiveCampaign.LoadSynchronous();
    auto* Boards=GetGameInstance()->GetSubsystem<UPBBoards>();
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
        if ((!Local && !Data.Read(Path)) || !Boards->Install(*Room,Local ? Boards->Playing : Data,Local))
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
    Stock->Arrive(*Room);
    const auto& Chapter=*Room->Campaign->Floors.FindByPredicate([this](const FPBChapter& F){return F.FloorId==Room->FloorId;});
    if (!Local) Room->StartTile->ShowRewards(Chapter.ArrivalGrants);
    Room->ExitTile->ShowRewards(Chapter.ExitGrants);
    if (!Local) Stock->RememberFloor(Room->FloorId);
    bReady = true;
    BeginArrival();
    SyncVisuals(0.f);
}

void APBBox::BeginArrival()
{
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
    Lift = -100.;
    Room->StartTile->SetActorLocation(FVector(Pos.X*100., Pos.Y*100., Pos.Z*100.+Lift));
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
    ReadInput();
    if (auto* PC=Cast<APlayerController>(Controller))
        if (auto* HUD=Cast<APBHUD>(PC->GetHUD()); HUD && HUD->BlocksGameplay())
        {
            if (HUD->IsRefitting()) HUD->AdvanceRefit(*this,Dt);
            return;
        }
    constexpr double FixedStep = 1./120.;
    Remainder += FMath::Min(double(Dt), .25);
    while (Remainder >= FixedStep)
    {
        const FVector Before = Pos;
        Step(FixedStep);
        if (State==EPBPhase::Free && bGround && Under()==Room->ExitTile && Room->ExitUnlocked()) BeginDeparture();
        if (State != EPBPhase::RideIn && (Pos-Before).SizeSquared()<1.)
            Jelly.Advance((Pos-Before)*(APBRoom::CellSize/FixedStep), bGround && Pos.Equals(Before,.000001), FixedStep);
        Remainder -= FixedStep;
    }
    SyncVisuals(Dt);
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
    if (CanRefit() && Stock->Fit(Id,Face)) { DressFaces(); UPBAudio::Cue(this,TEXT("Select")); }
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
        ShowFeedback(Item.Spec()->Label.ToString()+TEXT("仍在库存 · 到检修台装配"));
        return;
    }
    if (CooldownLeft(Id)>0.) return;
    const auto* Spec = Item.Spec();
    if (Spec->Activate(this,Cardinal(Rotation.RotateVector(Normal(Item.Face)))))
        Stock->SetReadyAt(Id,Time+Spec->Cooldown);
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
            DrumSpeed[Face]=840.f;
            const int32 Id=Stock->OnFace(Face);
            if (Id==INDEX_NONE) return false;
            const FVector Dir=RollerDirection(Face,Stock->Items()[Id].MountTurns);
            if (!(Outward.Z<-.99 ? RollOneCell(Dir) : WallRoll(Outward,Dir)))
            {
                ShowFeedback(TEXT("滚筒需要贴地或贴墙，箭头方向需留出空间"));
                return false;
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
        DressFaces();
    }
}

bool APBBox::WallRoll(FVector Contact,FVector Dir)
{
    if (FMath::Abs(Contact.Z)>.01 || !Room || !Room->Blocked(Pos+Contact)) return false;
    const FVector Base=Center(Cell(Pos),Pos.Z);
    if (!Pos.Equals(Base,.08) || !Room->ClearArc(Base,Base+Dir,0.)) return false;
    Pos=Base;
    BeforeRoll=Rotation;
    RollNormal=-Contact;
    RollAxis=FVector::CrossProduct(RollNormal,Dir);
    AirPull=false;
    // The wall supplies a short tangential impulse. Keep the vertical momentum
    // left at release, including gravity during contact.
    const double Duration=.32;
    const double V=Dir.Z/Duration+(bGround ? 0. : Velocity.Z);
    FVector End=Base+Dir;
    End.Z=Base.Z+V*Duration-.5*Gravity*Duration*Duration;
    if (Dir.Z>0.) End.Z+=.5*Gravity*Duration*Duration;
    if (bGround && Dir.Z==0. && Room->At(Cell(End),FMath::RoundToInt(Base.Z))) End.Z=Base.Z;
    if (Room->Blocked(End)) return false;
    ExitVelocity=FVector(0,0,(End.Z-Base.Z)/Duration-.5*Gravity*Duration);
    StartTraversal(EPBPhase::Roll,End,Duration);
    return true;
}

bool APBBox::RollOneCell(FVector Dir)
{
    if (!Settled() || !Under() || !FMath::IsNearlyZero(Dir.Z)) return false;
    BeforeRoll = Rotation;
    if (!Room->ClearArc(Pos,Pos+Dir,.21)) return false;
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
        ShowFeedback(Under()->bTurnSocket ? TEXT("转座本次已用 · 离开再进入") : TEXT("回转盘需要 @ 转座"));
        return true;
    }
    BeforeRoll = Rotation;
    RollAxis=Under()->Surface->Trait==EPBDeckTrait::Reverse ? Outward : -Outward;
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
        Room->EnterCircuit(Tile,FromRoll);
        ExitVelocity = Forward*Surface->ReleaseSpeed;
        StartTraversal(EPBPhase::Cross,Center(To,Pos.Z)+Forward*.501,.30);
        return;
    }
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
        if (Room->Blocked(Pos))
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
        if (Room->Blocked(Pos))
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
        if (Pos.Z < -3.5)
        {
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

void APBBox::BeginDeparture()
{
    State=EPBPhase::RideOut;
    Velocity=FVector::ZeroVector;
    FromPos=Pos;
    ToPos=Room->ExitTile->GetActorLocation()/Room->CellSize;
    Progress=0.;
    Stock->Orientation=Rotation;
    const FString Reward=Stock->CollectExit(*Room);
    Room->ExitTile->ClearRewards();
    UPBAudio::Cue(this,Reward.IsEmpty() ? TEXT("Lift") : TEXT("Salvage"));
    Interval=Reward.IsEmpty() ? 1.05 : 2.8;
    if (!Reward.IsEmpty())
    {
        ShowFeedback(TEXT("已回收 ")+Reward+TEXT(" · 下一层在起点装配"));
        MessageUntil=Time+Interval;
    }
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
        APBTile* Platform = Arrival ? Room->StartTile : Room->ExitTile;
        Lift = Arrival ? -100.*(1.-Alpha) : 145.*Alpha;
        if (!Arrival) Pos=FMath::Lerp(FromPos,ToPos,FMath::SmoothStep(0.,.20,Progress*Interval));
        const FVector Base=Platform->GetActorLocation();
        Platform->SetActorLocation(FVector(Base.X,Base.Y,Pos.Z*100.+Lift));
        if (Progress < 1.) return;
        State = Arrival ? EPBPhase::Free : EPBPhase::Complete;
        if (Arrival) Room->StartTile->ClearRewards();
        if (!Arrival && Room->HasNextFloor())
        {
            const int32 Next=Room->Campaign->Floors.IndexOfByPredicate([this](const FPBChapter& F){return F.FloorId==Room->FloorId;})+1;
            UPBBoards::Travel(this,Room->Campaign,Next,Room->bHard);
        }
        return;
    }
    const FVector Dir = ToPos-FromPos;
    if (State == EPBPhase::Roll)
    {
        const double Angle = UE_HALF_PI * Alpha;
        Pos = FromPos + Dir*(.5*(1.-FMath::Cos(Angle)+FMath::Sin(Angle)));
        Pos += RollNormal*(.5*(FMath::Sin(Angle)+FMath::Cos(Angle)-1.));
        if (RollNormal.Z==0. && !FMath::IsNearlyZero(Dir.Z))
            Pos.Z=FMath::Lerp(FromPos.Z,ToPos.Z,Progress)+.5*Gravity*Interval*Interval*Progress*(1.-Progress);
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
        if (Under()) Under()->Surface->OnEntered(this,Dir.GetSafeNormal2D());
    }
}

void APBBox::Restart()
{
    if (!bReady || State == EPBPhase::RideOut || State == EPBPhase::Complete) return;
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
    const FVector World(Pos.X*100.,Pos.Y*100.,Pos.Z*100.+45.+Lift);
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
    Yaw = FMath::FInterpTo(Yaw,TargetYaw,Dt,10.);
    int32 Width=1280,Height=720;
    if (auto* PC=Cast<APlayerController>(Controller)) PC->GetViewportSize(Width,Height);
    const double Aspect = Height>0 && Width>0 ? double(Width)/Height : 1.78;
    const double Distance = FMath::Max(690.,Room->BoardSpan*FMath::Max(2.05,Aspect*1.12));
    const FRotator View(-40.,Yaw,0.);
    const FVector Target = Room->BoardCenter+FVector(0,0,24);
    Camera->SetWorldLocationAndRotation(Target-View.Vector()*Distance,View);
}

float APBBox::Fade() const
{
    if (State==EPBPhase::RideIn) return FMath::Clamp(1.-Progress*2.,0.,1.);
    if (State==EPBPhase::RideOut) return FMath::Clamp(Progress*3.-2.,0.,1.);
    return 0.f;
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
    if (HUD && (!bTitle || HUD->BlocksGameplay()) &&
        (PC->WasInputKeyJustPressed(EKeys::Tab) || PC->WasInputKeyJustPressed(EKeys::Escape))) HUD->Back();
    if (HUD && HUD->PaintInput(*PC)) { bMouseHeld=false; return; }
    const bool bModal=bTitle || (HUD && HUD->BlocksGameplay());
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
        static const FKey Keys[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        for (int32 I=0;I<6;++I) if (PC->WasInputKeyJustPressed(Keys[I])) Fire(I);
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

