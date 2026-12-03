#include "Player/PBBox.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"

FVector APBBox::RefitPoint(FVector Local) const
{
    return Shell->GetComponentTransform().TransformPosition(Local);
}

FVector APBBox::RefitSocket(int32 Face) const
{
    return Sockets[Face]->GetComponentLocation();
}

int32 APBBox::RefitFaceHit(FVector Origin,FVector Ray) const
{
    const FTransform& Pose=Shell->GetComponentTransform();
    return LocalFaceHit(Pose.InverseTransformPosition(Origin),Pose.InverseTransformVector(Ray));
}

void APBBox::PresentRefit(float Flight,float Focus,int32 Face)
{
    // Only the display shell and camera move. The grid pose remains available
    // for inventory swaps, world face labels and resuming the room simulation.
    const FQuat BoardView=FRotator(-40,Yaw,0).Quaternion();
    const double Fly=FMath::SmoothStep(0.f,1.f,Flight);
    const double Turn=FMath::SmoothStep(0.f,1.f,Focus);
    const FQuat View=FRotator(FMath::Lerp(-40.,18.,Fly),Yaw,0).Quaternion();
    const FVector Eye=Camera->GetComponentLocation();
    Camera->SetWorldRotation(View);
    const FVector Start=BoardView.UnrotateVector(GetActorLocation()-Eye);
    constexpr double Depth=320.;
    const FVector At=FMath::Lerp(Start,FVector(Depth,0,0),Fly);

    int32 W=1280,H=720;
    if (auto* PC=Cast<APlayerController>(Controller)) PC->GetViewportSize(W,H);
    const double UiScale=FMath::Min(W/1220.,H/710.);
    const double CmPerPixel=2*Depth*FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView*.5))/FMath::Max(W,1);
    const double EndScale=W>0 && H>0 ? CmPerPixel*UiScale*(132.+32.*Turn)/90. : .25;
    const double NearestCorner=90.*FMath::RoundToInt((Yaw+45.)/90.)-45.;
    const FQuat Overview=FQuat(FVector::UpVector,FMath::DegreesToRadians(Yaw-NearestCorner))*Rotation;
    FQuat Facing=Overview;
    if (Face>=0)
    {
        const FVector TowardEye=BoardView.RotateVector(FVector(-1.,.22,.14).GetSafeNormal());
        const FQuat FaceOn=FQuat::FindBetweenNormals(Overview.RotateVector(Normal(Face)),TowardEye)*Overview;
        Facing=FQuat::Slerp(Overview,FaceOn,Turn);
    }
    const FQuat Pose=View*BoardView.Inverse()*FQuat::Slerp(Rotation,Facing,Fly);
    Shell->SetWorldTransform(FTransform(Pose,Eye+View.RotateVector(At),FVector(FMath::Lerp(1.,EndScale,Fly))));
    const double Pop=FMath::SmoothStep(.46f,1.f,Flight)*(1.-Turn);
    Body->SetCustomPrimitiveDataVector4(0,FVector4(0,0,0,GetActorLocation().Z));
    for (int32 I=0;I<6;++I)
    {
        Sockets[I]->SetRelativeLocation(Normal(I)*(45.+141.*Pop));
        if (Drums[I]->GetStaticMesh()) Drums[I]->SetCustomPrimitiveDataVector4(0,FVector4(0,0,0,GetActorLocation().Z));
        Sockets[I]->SetCustomPrimitiveDataVector4(0,FVector4(0,0,0,GetActorLocation().Z));
    }
}

