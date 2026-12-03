#include "UI/Archive/PBArchivePreview.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "World/PBRoom.h"

APBArchivePreview::APBArchivePreview()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/PushBox/Interface/M_ArchiveViewUI"));
    DisplayMaterial=Material.Object;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Stage"));
    Mount=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cartridge"));
    Mount->SetupAttachment(RootComponent);
    Mount->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Lens=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Lens"));
    Lens->SetupAttachment(RootComponent);
    Lens->ProjectionType=ECameraProjectionMode::Orthographic;
    Lens->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Lens->bCaptureEveryFrame=false;
    Lens->bCaptureOnMovement=false;
    Lens->ShowFlags.SetAtmosphere(false);
    Lens->ShowFlags.SetFog(false);
    Lens->ShowFlags.SetVolumetricFog(false);
    Lens->ShowFlags.SetBloom(false);
}

void APBArchivePreview::Inspect(const UPBModule* Module, const FPBTileEntry* Tile)
{
    if (!FApp::CanEverRender()) return;
    if (!Target)
    {
        Target=NewObject<UTextureRenderTarget2D>(this);
        Target->RenderTargetFormat=ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
        Target->ClearColor=FLinearColor::Black;
        Target->InitAutoFormat(512,512);
        Lens->TextureTarget=Target;
        Composite=UMaterialInstanceDynamic::Create(DisplayMaterial,this);
        if (Composite) Composite->SetTextureParameterValue(TEXT("Preview"),Target);
    }
    Lens->ShowOnlyActors.Reset();
    if (DisplayTile) { DisplayTile->Destroy(); DisplayTile=nullptr; }
    FVector Focus=GetActorLocation();
    if (Module)
    {
        Module->Dress(Mount);
        Lens->ShowOnlyActors.Add(this);
        Lens->OrthoWidth=78;
    }
    else if (Tile)
    {
        const FTransform Pose(FRotator::ZeroRotator,Focus);
        DisplayTile=GetWorld()->SpawnActorDeferred<APBTile>(APBTile::StaticClass(),Pose,this);
        if (!DisplayTile) return;
        DisplayTile->Surface=Tile->Surface;
        DisplayTile->bTurnSocket=Tile->bSocket;
        DisplayTile->bRollContact=Tile->bRoll;
        DisplayTile->Tags.Add(TEXT("ArchivePreview"));
        DisplayTile->FinishSpawning(Pose);
        Lens->ShowOnlyActors.Add(DisplayTile);
        Focus.Z-=10;
        Lens->OrthoWidth=146;
    }
    const FVector Offset(100,-150,155);
    Lens->SetWorldLocationAndRotation(Focus+Offset,(-Offset).Rotation());
    Lens->CaptureScene();
}

void APBArchivePreview::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(DisplayTile)) DisplayTile->Destroy();
    Super::EndPlay(Reason);
}

