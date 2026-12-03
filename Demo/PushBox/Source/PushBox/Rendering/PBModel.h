#pragma once

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace PBModel
{
    // Called from actor constructors. Engine primitives are hard references for cooking.
    inline UStaticMesh* Shape(bool Round)
    {
        static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Game/PushBox/Models/SM_RoundedCase.SM_RoundedCase"));
        static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        return Round ? Cylinder.Object : Cube.Object;
    }

    inline UStaticMeshComponent* Part(AActor* Owner, FName Name, USceneComponent* Parent, bool Round, FVector Offset, FVector Scale)
    {
        auto* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(Parent);
        Part->SetStaticMesh(Shape(Round));
        static ConstructorHelpers::FObjectFinder<UMaterialInterface> Base(TEXT("/Game/PushBox/Orbital/M_OrbitalToon.M_OrbitalToon"));
        Part->SetMaterial(0,Base.Object);
        Part->SetRelativeLocation(Offset);
        Part->SetRelativeScale3D(Scale);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return Part;
    }

    inline void Paint(UStaticMeshComponent* Part, FLinearColor Color, UMaterialInterface* Base = nullptr)
    {
        if (!Base) Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/PushBox/Orbital/M_OrbitalToon.M_OrbitalToon"));
        auto* Material = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
        if (!Material || Material->Parent != Base)
            Material = Part->CreateDynamicMaterialInstance(0, Base);
        if (Material) Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
}

