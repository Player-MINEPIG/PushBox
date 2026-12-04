#include "World/PBRoom.h"
#include "Campaign/PBInventory.h"
#include "Engine/GameInstance.h"
#include "Rendering/PBModel.h"
#include "EngineUtils.h"
#include "Components/TextRenderComponent.h"
#include "Components/InstancedStaticMeshComponent.h"

namespace
{
    const TCHAR* CircuitGlyph(EPBCircuit CircuitType)
    {
        static const TCHAR* Marks[] = {TEXT(""),TEXT("*"),TEXT("+"),TEXT("B"),TEXT("A"),TEXT("X"),TEXT("1"),TEXT("2"),TEXT("3")};
        return Marks[static_cast<int32>(CircuitType)];
    }
}

APBTile::APBTile()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("TileOrigin"));
    Chassis = PBModel::Part(this, TEXT("Chassis"), RootComponent, false, FVector(0,0,-18), FVector(.86,.86,.18));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Frame(TEXT("/Game/PushBox/Orbital/SM_OrbitalDeck.SM_OrbitalDeck"));
    Chassis->SetStaticMesh(Frame.Object);
    Deck = PBModel::Part(this,TEXT("Deck"),RootComponent,false,FVector(0,0,-6),FVector(.975,.975,.12));
    Mark = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CircuitMark"));
    Mark->SetupAttachment(RootComponent);
    Mark->SetRelativeLocation(FVector(0,0,3));
    Mark->SetRelativeRotation(FRotator(90,0,0));
    Mark->SetHorizontalAlignment(EHTA_Center);
    Mark->SetVerticalAlignment(EVRTA_TextCenter);
    Mark->SetWorldSize(49.f);
    Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Spiral=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("TurnSpiral"));
    Spiral->SetupAttachment(RootComponent);
    Spiral->SetStaticMesh(PBModel::Shape(false));
    Spiral->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Spiral->SetCastShadow(false);
    for (int32 I=0; I<5; ++I)
        Stripes.Add(PBModel::Part(this,*FString::Printf(TEXT("Inlay%d"),I),RootComponent,false,FVector::ZeroVector,FVector(.055,.78,.025)));
}

void APBTile::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Style();
}

void APBTile::BeginPlay()
{
    Super::BeginPlay();
    Style();
    if (bLiftLocked) DisplayLift(false);
}

void APBTile::ShowRewards(const TArray<FPBGrant>& Grants)
{
    ClearRewards();
    for (const auto& Grant:Grants)
    {
        const UPBModule* Module=Grant.Module.GetDefaultObject();
        if (!Module || !Module->FaceMesh) continue;
        auto* Display=NewObject<UStaticMeshComponent>(this);
        Display->SetupAttachment(RootComponent);
        Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Display->SetRelativeScale3D(FVector(.8));
        Module->Dress(Display);
        Display->RegisterComponent();
        Rewards.Add(Display);
    }
    SetActorTickEnabled(!Rewards.IsEmpty());
    if (!Rewards.IsEmpty()) Tick(0);
}

void APBTile::ClearRewards()
{
    for (const auto& Display:Rewards) Display->DestroyComponent();
    Rewards.Reset();
    SetActorTickEnabled(false);
}

void APBTile::Tick(float Dt)
{
    Super::Tick(Dt);
    const double T=GetWorld()->GetTimeSeconds();
    for (int32 I=0;I<Rewards.Num();++I)
    {
        const double X=(I-(Rewards.Num()-1)*.5)*45.;
        Rewards[I]->SetRelativeLocationAndRotation(FVector(X,0,56.+5.*FMath::Sin(2.*T)),
            FRotator(38.,20.+T*32.,0));
    }
}

void APBTile::Style()
{
    if (!Surface) return;
    Mark->SetRelativeLocation(FVector(HasSocket() ? -11. : 0.,0.,3.));
    Mark->SetWorldSize(HasSocket() ? 37.f : 49.f);
    Spiral->ClearInstances();
    Spiral->SetVisibility(HasSocket());
    DisplayCircuit(false);
    Chassis->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PushBox/Orbital/SM_OrbitalDeck.SM_OrbitalDeck")));
    Chassis->EmptyOverrideMaterials();
    Chassis->SetRelativeLocation(FVector::ZeroVector);
    Chassis->SetRelativeScale3D(FVector::OneVector);
    Deck->SetRelativeScale3D(FVector(.852,.852,.10));
    Deck->SetRelativeLocation(FVector(0.,0.,-4.8));
    PBModel::Paint(Deck, Surface->Color, Surface->DeckFinish);
    for (int32 I=0; I<Stripes.Num(); ++I)
    {
        Stripes[I]->SetVisibility(I < Surface->Ribs);
        Stripes[I]->SetRelativeLocation(FVector((I - (Surface->Ribs-1)*.5) * 15.,0,1.));
        PBModel::Paint(Stripes[I], FLinearColor(.06,.10,.14));
    }
    if (HasSocket()) DisplaySocket(true);
}

void APBTile::DisplaySocket(bool bReady)
{
    const bool Centered=Surface && Surface->Circuit==EPBCircuit::None && !bRollContact &&
        !Surface->bWorkshop && Surface->Ribs==0 && Surface->GetFName()!=TEXT("LiftExit");
    Spiral->SetRelativeLocation(FVector(Centered ? 0. : 19.,0.,3.5));
    Spiral->SetRelativeScale3D(FVector(Centered ? 1. : .53));
    PBModel::Paint(Spiral,bReady ? FLinearColor(.23,.013,.49) : FLinearColor(.075,.075,.09));
    if (!Spiral->GetInstanceCount())
    {
        // Positive world yaw runs clockwise when viewed from above.
        const double Sign=Surface->TurnSign();
        auto Point=[Sign](double T)
        {
            const double A=Sign*(T*7.1-2.);
            return FVector(FMath::Cos(A),FMath::Sin(A),0.)*(3.+20.*T);
        };
        auto Stroke=[this](FVector A,FVector B,double Width)
        {
            const FVector D=B-A;
            Spiral->AddInstance(FTransform(D.Rotation(),(A+B)*.5,FVector(D.Size()+1.6,Width,1.4)/100.));
        };
        for (int32 I=0;I<52;++I) Stroke(Point(I/52.),Point((I+1)/52.),4.6);
        const FVector Tip=Point(1.),Forward=(Tip-Point(.998)).GetSafeNormal();
        const FVector Side=FVector::CrossProduct(FVector::UpVector,Forward);
        for (int32 I=0;I<=10;++I)
        {
            const FVector P=Tip+Forward*(I-3.);
            const FVector Wing=Side*(8.-.77*I);
            Stroke(P-Wing,P+Wing,2.);
        }
    }
    for (int32 I=3;I<5;++I)
    {
        Stripes[I]->SetVisibility(true);
        Stripes[I]->SetRelativeLocation(FVector(I==3 ? -34. : 34.,0,1.6));
        Stripes[I]->SetRelativeScale3D(FVector(.078,.65,.029));
        PBModel::Paint(Stripes[I],bReady ? FLinearColor(.36,.045,.73) : FLinearColor(.08,.07,.09));
    }
}

FIntPoint APBRoom::Grid(const FVector& World)
{
    return FIntPoint(FMath::FloorToInt(World.X / CellSize + .5),FMath::FloorToInt(World.Y / CellSize + .5));
}

FString FPBTileEntry::Name() const
{
    if (bRoll && Surface->Circuit==EPBCircuit::Switch) return TEXT("R+ 滚压换相台");
    if (bSocket && bRoll) return TEXT("螺旋转座 · R 滚压触点");
    if (bSocket) return TEXT("螺旋转座");
    if (bRoll) return TEXT("R 滚压触点");
    return Surface->Label.ToString();
}

FString FPBTileEntry::Instructions() const
{
    FString Terrain=Surface->Description.ToString();
    if (Surface->GetFName()==TEXT("LiftExit"))
        Terrain=TEXT("抵达金色电梯后选择去向。带星标的楼层要先点亮全部信标。\n灰色电梯上显示 *，可以借道。");
    else if (Surface->GetFName()==TEXT("Ice"))
        Terrain=TEXT("冰面摩擦小，点火后会滑得更远。\n停稳后，贴地的翻滚器可以沿箭头方向翻滚。\n如果落点悬空，方块会掉下去。");
    else if (Surface->Circuit==EPBCircuit::Beacon)
        Terrain=TEXT("在星标格心停稳即可点亮。点亮本层全部星标后，终点电梯恢复金色。");
    if (!bSocket && !bRoll) return Terrain;
    TArray<FString> Lines;
    if (bSocket)
    {
        Lines.Add(TEXT("盘面贴地，停稳后沿箭头转九十度。"));
        Lines.Add(TEXT("箭头变灰后，离开再回来即可再转。"));
    }
    if (bRoll && Surface->Circuit==EPBCircuit::Switch)
    {
        Lines.Add(TEXT("只有用翻滚器翻入才切换蓝相和琥珀相。\n推进、滑过或停在上面都保持当前门色。"));
        return FString::Join(Lines,TEXT("\n"));
    }
    if (bRoll) Lines.Add(TEXT("用翻滚器滚入 R 格，点亮触点。\n叠在换相台上会变成 R+，只有翻入才换相。"));
    Lines.Add(Surface->Label.ToString()+TEXT(" · ")+Terrain);
    return FString::Join(Lines,TEXT("\n"));
}

APBTile* APBRoom::PickTile(FVector Origin,FVector Ray,double MaxDistance) const
{
    APBTile* Picked=nullptr;
    // Tiles have no physics collision. Include the visible sides and moving elevators.
    const FVector End=Origin+Ray*MaxDistance;
    for (const auto& Pair:Tiles)
    {
        const FVector AtWorld=Pair.Value->GetActorLocation();
        const FBox Bounds(AtWorld+FVector(-49,-49,Pair.Key.Z ? -100 : -24),AtWorld+FVector(49,49,.2));
        FVector Hit,Normal;
        float T;
        if (FMath::LineExtentBoxIntersection(Bounds,Origin,End,FVector::ZeroVector,Hit,Normal,T))
        {
            const double Distance=(Hit-Origin).Size();
            if (Distance<MaxDistance) { MaxDistance=Distance; Picked=Pair.Value; }
        }
    }
    return Picked;
}

APBTile* APBRoom::At(FIntPoint Cell,int32 Height) const
{
    const auto* Found = Tiles.Find({Cell.X,Cell.Y,Height});
    return Found ? Found->Get() : nullptr;
}

// Raised decks occupy the cell below their walking surface.
bool APBRoom::Blocked(FVector Feet) const
{
    const FIntPoint XY=Grid(Feet*CellSize);
    const int32 Bottom=FMath::FloorToInt(Feet.Z+.001);
    for (int32 H=Bottom+1;H<=Bottom+2;++H)
        if (Feet.Z+.9>H-1.+.001 && Feet.Z<H-.001 && At(XY,H)) return true;
    return false;
}

bool APBRoom::ClearArc(FVector From,FVector To,double Rise) const
{
    const int32 Steps=FMath::CeilToInt((FVector::Distance(From,To)+Rise+1)*12);
    for (int32 I=1;I<=Steps;++I)
    {
        const double T=double(I)/Steps;
        if (Blocked(FMath::Lerp(From,To,T)+FVector::UpVector*(4*Rise*T*(1-T)))) return false;
    }
    return true;
}

bool APBRoom::IndexTiles()
{
    if (!Campaign || !Campaign->Floors.ContainsByPredicate([this](const FPBChapter& F){ return F.FloorId == FloorId; }))
    {
        UE_LOG(LogTemp, Error, TEXT("Missing campaign entry for %s"), *FloorId.ToString());
        return false;
    }
    UsedSocket=nullptr;
    bLayered=false;
    Tiles.Empty();
    FBox Bounds(ForceInit);
    for (TActorIterator<APBTile> It(GetWorld()); It; ++It)
    {
        APBTile* Tile = *It;
        if (Tile->ActorHasTag(TEXT("ArchivePreview"))) continue;
        const FVector P = Tile->GetActorLocation();
        const FIntVector Cell=FIntVector(Grid(P).X,Grid(P).Y,FMath::RoundToInt(P.Z/CellSize));
        if (!Tile->Surface || Tiles.Contains(Cell) || !FMath::IsNearlyEqual(P.X,Cell.X*CellSize,.1) ||
            !FMath::IsNearlyEqual(P.Y,Cell.Y*CellSize,.1) || !FMath::IsNearlyEqual(P.Z,Cell.Z*CellSize,.1))
        {
            UE_LOG(LogTemp, Error, TEXT("Invalid tile %s in floor %s"), *Tile->GetName(), *FloorId.ToString());
            return false;
        }
        Tiles.Add(Cell, Tile);
        if (Tile==StartTile) StartHeight=Cell.Z;
        if (Cell.Z>0)
        {
            bLayered=true;
            auto* Wall=NewObject<UStaticMeshComponent>(Tile);
            Wall->SetupAttachment(Tile->GetRootComponent());
            Wall->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Wall->SetRelativeLocation(FVector(0,0,-58));
            Wall->SetRelativeScale3D(FVector(.98,.98,.84));
            PBModel::Paint(Wall,FLinearColor(.016,.042,.078));
            Wall->RegisterComponent();
            auto Trim=[&](FLinearColor Color)
            {
                auto* Parts=NewObject<UInstancedStaticMeshComponent>(Tile);
                Parts->SetupAttachment(Tile->GetRootComponent());
                Parts->SetStaticMesh(Wall->GetStaticMesh());
                Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                PBModel::Paint(Parts,Color);
                Parts->RegisterComponent();
                return Parts;
            };
            auto* Frame=Trim(FLinearColor(.064,.14,.22));
            auto* Light=Trim(FLinearColor(.035,.68,.8));
            // Read the landing height from either camera orbit without covering the deck glyph.
            for (int Side=0;Side<4;++Side)
            {
                const FRotator Facing(0.,Side*90.,0.);
                auto Bar=[&](UInstancedStaticMeshComponent* Parts,FVector Offset,FVector Size)
                {
                    Parts->AddInstance(FTransform(Facing,Facing.RotateVector(Offset),Size/100.));
                };
                Bar(Frame,{49,0,-30},{1,94,5});
                Bar(Frame,{49,0,-92},{1,94,6});
                for (double Y:{-41.,41.})
                {
                    Bar(Frame,{49,Y,-61},{1,7,60});
                    Bar(Light,{49.6,Y,-61},{.4,1.5,24});
                }
                Bar(Light,{49.6,0,-92},{.4,20,1.5});
                auto* Number=NewObject<UTextRenderComponent>(Tile);
                Number->SetupAttachment(Tile->GetRootComponent());
                Number->SetRelativeLocation(Facing.Vector()*49.2+FVector(0,0,-59));
                Number->SetRelativeRotation(Facing);
                Number->SetHorizontalAlignment(EHTA_Center);
                Number->SetVerticalAlignment(EVRTA_TextCenter);
                Number->SetWorldSize(38);
                Number->SetText(FText::AsNumber(Cell.Z));
                Number->SetTextRenderColor(FColor(126,225,240));
                Number->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Number->RegisterComponent();
            }
        }
        Bounds += P;
    }
    if (FloorId.IsNone() || !StartTile || !ExitTile || StartTile == ExitTile ||
        At(Grid(StartTile->GetActorLocation()),StartHeight) != StartTile || At(Grid(ExitTile->GetActorLocation()),FMath::RoundToInt(ExitTile->GetActorLocation().Z/CellSize)) != ExitTile)
    {
        UE_LOG(LogTemp, Error, TEXT("Invalid floor endpoints: %s"), *GetName());
        return false;
    }
    BoardCenter = Bounds.GetCenter();
    BoardSpan = Bounds.GetSize().Size() + CellSize;
    ResetCircuit();
    return true;
}

void APBTile::DisplayCircuit(bool bActive)
{
    const auto CircuitType = Surface->Circuit;
    if (CircuitType==EPBCircuit::None && !bRollContact && Surface->Trait!=EPBDeckTrait::Plain)
    {
        const auto Trait=Surface->Trait;
        Mark->SetVisibility(Trait!=EPBDeckTrait::Reverse);
        Mark->SetText(FText::FromString(Trait==EPBDeckTrait::Anchor ? TEXT("U") :
            Trait==EPBDeckTrait::Brake ? TEXT("II") : TEXT("~")));
        Mark->SetTextRenderColor(FColor::White);
        return;
    }
    Mark->SetVisibility(CircuitType != EPBCircuit::None || bRollContact);
    if (CircuitType == EPBCircuit::None && !bRollContact) return;
    const bool bGate = CircuitType == EPBCircuit::AmberGate || CircuitType == EPBCircuit::BlueGate;
    const TCHAR* Symbol = bRollContact ? TEXT("R") : CircuitGlyph(CircuitType);
    if (bRollContact && CircuitType==EPBCircuit::Switch) Symbol=TEXT("R+");
    if (bActive && CircuitType == EPBCircuit::Fuse) Symbol = TEXT("#");
    else if (bActive && !bGate && CircuitType != EPBCircuit::Switch) Symbol = TEXT("OK");
    Mark->SetText(FText::FromString(Symbol));
    Mark->SetTextRenderColor(CircuitType == EPBCircuit::Switch ? FColor(23,37,40) :
        bActive && CircuitType != EPBCircuit::Fuse ? FColor::White : FColor(194,210,218));
    FLinearColor Color = Surface->Color;
    if ((bGate && !bActive) || (CircuitType == EPBCircuit::Fuse && bActive)) Color *= .20f;
    PBModel::Paint(Deck, Color, Surface->DeckFinish);
}

void APBRoom::ResetCircuit()
{
    Lit.Reset();
    Spent.Reset();
    LastDock = nullptr;
    if (UsedSocket) UsedSocket->DisplaySocket(true);
    UsedSocket = nullptr;
    NextMark = 1;
    Targets = 0;
    BeaconCount=0;
    bAmber = bHasGates = false;
    for (const auto& Pair : Tiles)
    {
        APBTile* Tile = Pair.Value;
        const auto CircuitType = Tile->Surface->Circuit;
        if (CircuitType==EPBCircuit::Beacon) ++BeaconCount;
        if ((Tile->bRollContact && CircuitType!=EPBCircuit::Switch) || CircuitType == EPBCircuit::Beacon || CircuitType >= EPBCircuit::First) ++Targets;
        bHasGates |= CircuitType == EPBCircuit::Switch;
        Tile->DisplayCircuit(CircuitType == EPBCircuit::BlueGate);
    }
    RemainingBeacons=BeaconCount;
    ExitTile->DisplayLift(ExitUnlocked());
}

void APBTile::DisplayLift(bool bUnlocked)
{
    bLiftLocked=!bUnlocked;
    PBModel::Paint(Deck,bUnlocked ? Surface->Color : FLinearColor(.16,.18,.22),Surface->DeckFinish);
    Mark->SetText(FText::FromString(TEXT("*")));
    Mark->SetTextRenderColor(FColor(255,228,164));
    Mark->SetVisibility(!bUnlocked);
}

bool APBRoom::CanEnter(const APBTile* Tile) const
{
    if (!Tile) return false;
    if (Tile==ExitTile) return true;
    switch (Tile->Surface->Circuit)
    {
    case EPBCircuit::Fuse: return !Spent.Contains(Tile);
    case EPBCircuit::BlueGate: return !bAmber;
    case EPBCircuit::AmberGate: return bAmber;
    default: return true;
    }
}

bool APBRoom::EngageSocket(APBTile* Tile)
{
    if (!Tile || bSealGyro || !Tile->HasSocket() || Tile==UsedSocket) return false;
    UsedSocket=Tile;
    Tile->DisplaySocket(false);
    return true;
}

void APBRoom::EnterCircuit(APBTile* Tile,bool bRolled)
{
    LastDock = nullptr;
    if (UsedSocket && Tile!=UsedSocket)
    {
        UsedSocket->DisplaySocket(true);
        UsedSocket=nullptr;
    }
    if (bRolled && Tile->bRollContact && Tile->Surface->Circuit==EPBCircuit::Switch)
        ChangePhase();
    else if (bRolled && Tile->bRollContact && Tile->Surface->Circuit!=EPBCircuit::Beacon)
    {
        Lit.Add(Tile);
        Tile->DisplayCircuit(true);
    }
    if (Tile->Surface->Circuit == EPBCircuit::Fuse)
    {
        Spent.Add(Tile);
        Tile->DisplayCircuit(true);
    }
}

void APBRoom::ChangePhase()
{
    bAmber = !bAmber;
    for (const auto& Pair : Tiles)
    {
        const auto Gate = Pair.Value->Surface->Circuit;
        if (Gate == EPBCircuit::BlueGate || Gate == EPBCircuit::AmberGate)
            Pair.Value->DisplayCircuit(CanEnter(Pair.Value));
    }
}

void APBRoom::DockCircuit(APBTile* Tile)
{
    if (!Tile || Tile == LastDock) return;
    LastDock = Tile;
    const auto CircuitType = Tile->Surface->Circuit;
    if (CircuitType==EPBCircuit::Switch && !Tile->bRollContact) ChangePhase();
    const int32 Number = int32(CircuitType)-int32(EPBCircuit::First)+1;
    if (CircuitType == EPBCircuit::Beacon || (CircuitType >= EPBCircuit::First && Number == NextMark))
    {
        if (CircuitType==EPBCircuit::Beacon && !Lit.Contains(Tile))
        {
            --RemainingBeacons;
            if (ExitUnlocked()) ExitTile->DisplayLift(true);
        }
        if (CircuitType >= EPBCircuit::First) ++NextMark;
        Lit.Add(Tile);
        Tile->DisplayCircuit(true);
    }
}

FString APBRoom::CircuitStatus() const
{
    FString Status;
    if (BeaconCount) Status=FString::Printf(TEXT("信标 %d/%d · %s"),BeaconCount-RemainingBeacons,BeaconCount,
        ExitUnlocked() ? TEXT("电梯就绪") : TEXT("电梯锁定"));
    else if (Targets) Status=FString::Printf(TEXT("选做巡检 %d / %d"),Lit.Num(),Targets);
    if (bHasGates) Status += bAmber ? TEXT("   琥珀门 A 开") : TEXT("   蓝门 B 开");
    return Status;
}

int32 APBRoom::NextFloorIndex() const
{
    if (!Campaign) return INDEX_NONE;
    const int32 Index=Campaign->Floors.IndexOfByPredicate([this](const FPBChapter& F){return F.FloorId==FloorId;});
    if (Index>=0)
        for (int32 I=Index+1;I<Campaign->Floors.Num();++I)
            if (Campaign->Floors[I].Available[bHard]) return I;
    return INDEX_NONE;
}

bool APBRoom::HasNextFloor() const
{
    return Campaign && GetGameInstance()->GetSubsystem<UPBInventory>()->CanPlay(*Campaign,NextFloorIndex(),bHard);
}

