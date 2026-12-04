#include "Equipment/PBModule.h"
#include "Player/PBBox.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

bool UPBModule::Activate_Implementation(APBBox*, FVector) const { return false; }

void UPBModule::Dress(UStaticMeshComponent* Mount,bool bArticulated) const
{
    Mount->EmptyOverrideMaterials();
    Mount->SetStaticMesh(bArticulated && HousingMesh && DrumMesh ? HousingMesh.Get() : FaceMesh.Get());
    const int32 Slot = Mount->GetMaterialIndex(RimSlot);
    if (Slot!=INDEX_NONE)
        if (auto* Rim=Mount->CreateDynamicMaterialInstance(Slot))
            Rim->SetVectorParameterValue(TEXT("Color"),Style().Color);
}

UPBThruster::UPBThruster()
{
    Label = FText::FromString(TEXT("推进器"));
    Feature = TEXT("Translation");
    Description = FText::FromString(TEXT("沿喷口的反方向施加一次推力。\n在普通甲板上，从静止起步可滑行一格。\n喷口朝下时，方块会被推向空中。\n在冰面上保留余速，冷却结束后可再次点火。"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/Game/PushBox/Interface/T_Thruster.T_Thruster"));
    Sprite = Icon.Object;
    Cooldown = .75f;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cartridge(TEXT("/Game/PushBox/Orbital/SM_FlushThruster.SM_FlushThruster"));
    FaceMesh = Cartridge.Object;
    MotionSign = -1;
}

bool UPBThruster::Activate_Implementation(APBBox* Box, FVector Outward) const
{
    return Box && Box->ApplyGridImpulse(-Outward * Impulse);
}

UPBRoller::UPBRoller()
{
    Label = FText::FromString(TEXT("翻滚器"));
    Feature = TEXT("Rotation");
    Description = FText::FromString(TEXT("贴地或贴墙后，滚筒沿箭头翻滚。贴墙可向上或横向翻身，离墙后会下落。\n在改装界面用 Q/E 调整箭头方向。\n冰面也能起滚。前方悬空时，方块会翻出边缘并坠落。"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/Game/PushBox/Interface/T_Roller.T_Roller"));
    Sprite = Icon.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cartridge(TEXT("/Game/PushBox/Orbital/Marked/SM_FlushRoller.SM_FlushRoller"));
    FaceMesh = Cartridge.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Housing(TEXT("/Game/PushBox/Orbital/Marked/SM_RollerHousing.SM_RollerHousing"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Drum(TEXT("/Game/PushBox/Orbital/SM_TractionDrum.SM_TractionDrum"));
    HousingMesh=Housing.Object;
    DrumMesh=Drum.Object;
    DrumOffset=FVector(0,0,-12.6);
    MotionSign = 0;
}

bool UPBRoller::Activate_Implementation(APBBox* Box, FVector Outward) const
{
    return Box && Box->DriveRoller(Outward);
}

UPBGyro::UPBGyro()
{
    Label = FText::FromString(TEXT("回转盘"));
    Feature = TEXT("Steering");
    Description = FText::FromString(TEXT("盘面贴住 @ 转座，停稳后转九十度，东转南。\n每次进格只能转一次。部分检修关整层封印回转盘。"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Disk(TEXT("/Game/PushBox/Orbital/SM_ContactGyro"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Seat(TEXT("/Game/PushBox/Orbital/SM_GyroSeat"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Pad(TEXT("/Game/PushBox/Orbital/SM_GyroPlate"));
    HousingMesh=Seat.Object;
    DrumMesh=Pad.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/Game/PushBox/Interface/T_Gyro"));
    FaceMesh = Disk.Object;
    Sprite = Icon.Object;
}
bool UPBGyro::Activate_Implementation(APBBox* Box, FVector Outward) const { return Box && Box->Pivot(Outward); }

UPBVault::UPBVault()
{
    Label = FText::FromString(TEXT("跨隙足"));
    Feature = TEXT("Vault");
    Description = FText::FromString(TEXT("停稳时向安装面方向跨过一格空隙，落在隔岸格心。\n脚掌须朝水平断口，隔岸须可进入。落地保持六面朝向。"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Foot(TEXT("/Game/PushBox/Orbital/SM_ServiceHatch"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/Game/PushBox/Interface/T_Vault"));
    FaceMesh = Foot.Object;
    Sprite = Icon.Object;
    MotionSign = 1;
}
bool UPBVault::Activate_Implementation(APBBox* Box, FVector Outward) const { return Box && Box->Vault(Outward); }


UPBMagnet::UPBMagnet()
{
    Label=FText::FromString(TEXT("磁引器"));
    Feature=TEXT("Magnet");
    Description=FText::FromString(TEXT("停稳后，朝安装面的水平方向牵引。\n隔着至少一格空隙，第一块甲板必须是磁锚。\n距离不限，抵达后保持朝向。"));
    FaceMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PushBox/Orbital/SM_Magnet.SM_Magnet"));
    Sprite=LoadObject<UTexture2D>(nullptr,TEXT("/Game/PushBox/Interface/T_Magnet.T_Magnet"));
    MotionSign=1;
}

bool UPBMagnet::Activate_Implementation(APBBox* Box,FVector Outward) const
{
    return Box && Box->PullToAnchor(Outward);
}
