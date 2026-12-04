#pragma once

#include "CoreMinimal.h"

// World-space displacement in cm at the crown. The material pins the bottom
// vertices and interpolates to this displacement across the 90 cm shell.
struct FPBJellyMotion
{
    FVector Crown = FVector::ZeroVector;
    FVector Rate = FVector::ZeroVector;
    FVector PreviousVelocity = FVector::ZeroVector;
    FVector RunUp = FVector::ZeroVector;
    static constexpr double Height = 90.;

    void Advance(FVector BaseVelocity, bool bStoppedOnFloor, double Dt)
    {
        Rate -= (BaseVelocity - PreviousVelocity) * .60;
        PreviousVelocity = BaseVelocity;
        const FVector Horizontal(BaseVelocity.X, BaseVelocity.Y, 0.);
        if (Horizontal.SizeSquared() > RunUp.SizeSquared() || FVector::DotProduct(Horizontal,RunUp) < 0.)
            RunUp = Horizontal;
        if (bStoppedOnFloor)
        {
            // Friction spreads the deceleration across the glide. Release the
            // stored directional strain once the contact patch actually locks.
            Rate += RunUp.GetClampedToMaxSize(340.) * .74;
            RunUp = FVector::ZeroVector;
        }
        Rate += (-245.*Crown - 8.2*Rate)*Dt;
        Crown = (Crown + Rate*Dt).GetClampedToMaxSize(17.);
        if (Crown.IsNearlyZero(.015) && Rate.IsNearlyZero(.15))
            Crown = Rate = FVector::ZeroVector;
    }

    FVector Unbend(FVector Point) const
    {
        const double RestZ = (Point.Z - .5*Crown.Z)/(1.+Crown.Z/Height);
        return Point - Crown*((RestZ+Height*.5)/Height);
    }

    FVector UnbendDirection(FVector Direction) const
    {
        return Direction - Crown*(Direction.Z/(Height+Crown.Z));
    }
};

