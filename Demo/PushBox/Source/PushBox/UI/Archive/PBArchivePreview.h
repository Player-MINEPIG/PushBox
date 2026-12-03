#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PBArchivePreview.generated.h"

class UPBModule;
struct FPBTileEntry;
class APBTile;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

UCLASS(Transient)
class APBArchivePreview : public AActor
{
    GENERATED_BODY()
public:
    APBArchivePreview();
    void Inspect(const UPBModule* Module, const FPBTileEntry* Tile);
    UMaterialInstanceDynamic* Image() const { return Composite; }
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mount;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Lens;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Target;
    UPROPERTY() TObjectPtr<UMaterialInterface> DisplayMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Composite;
    UPROPERTY() TObjectPtr<APBTile> DisplayTile;
};

