#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Equipment/PBFeaturePalette.h"
#include "PBModule.generated.h"

class APBBox;

UCLASS(Abstract, Blueprintable)
class PUSHBOX_API UPBModule : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module") FText Label;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module") FName Feature;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module", meta=(MultiLine=true)) FText Description;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module") TObjectPtr<UTexture2D> Sprite;
    UPROPERTY(EditDefaultsOnly, Category="Appearance") FName RimSlot = TEXT("Ceramic");
    const FPBFeatureStyle& Style() const { return UPBFeaturePalette::Find(Feature); }
    void Dress(UStaticMeshComponent* Mount,bool bArticulated=false) const;
    // Optional animated assembly. The drum mesh is centered on its local X axle.
    UPROPERTY(EditDefaultsOnly,Category="Appearance") TObjectPtr<UStaticMesh> HousingMesh;
    UPROPERTY(EditDefaultsOnly,Category="Appearance") TObjectPtr<UStaticMesh> DrumMesh;
    UPROPERTY(EditDefaultsOnly,Category="Appearance") FVector DrumOffset=FVector::ZeroVector;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module", meta=(ClampMin="0")) float Cooldown = 0.f;
    // Mesh origin is the socket face. Negative local Z is inside the cube.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module") TObjectPtr<UStaticMesh> FaceMesh;
    // +1 points out of the mount, -1 points into it, 0 has no directional cue.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Module", meta=(ClampMin="-1",ClampMax="1")) int32 MotionSign = 0;
    UFUNCTION(BlueprintNativeEvent, Category="Module") bool Activate(APBBox* Box, FVector Outward) const;
    virtual bool Activate_Implementation(APBBox* Box, FVector Outward) const;
};

UCLASS()
class PUSHBOX_API UPBThruster : public UPBModule
{
    GENERATED_BODY()
public:
    UPBThruster();
    virtual bool Activate_Implementation(APBBox* Box, FVector Outward) const override;
    UPROPERTY(EditDefaultsOnly, Category="Module", meta=(ClampMin="0")) float Impulse = 3.f;
};

UCLASS()
class PUSHBOX_API UPBRoller : public UPBModule
{
    GENERATED_BODY()
public:
    UPBRoller();
    virtual bool Activate_Implementation(APBBox* Box, FVector Outward) const override;
};

UCLASS()
class PUSHBOX_API UPBGyro : public UPBModule
{
    GENERATED_BODY()
public:
    UPBGyro();
    virtual bool Activate_Implementation(APBBox* Box, FVector Outward) const override;
};

UCLASS()
class PUSHBOX_API UPBVault : public UPBModule
{
    GENERATED_BODY()
public:
    UPBVault();
    virtual bool Activate_Implementation(APBBox* Box, FVector Outward) const override;
};


UCLASS()
class PUSHBOX_API UPBMagnet : public UPBModule
{
    GENERATED_BODY()
public:
    UPBMagnet();
    virtual bool Activate_Implementation(APBBox* Box, FVector Outward) const override;
};
