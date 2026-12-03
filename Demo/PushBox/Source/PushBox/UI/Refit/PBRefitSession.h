#pragma once
#include "CoreMinimal.h"

// Face and Choice are local socket and inventory indices. An empty choice
// reserves a row in the carousel even when the player owns no spare parts.
struct FPBRefitSession
{
    float Flight=0, Focus=0;
    int32 Face=INDEX_NONE, Choice=INDEX_NONE;
    int32 MountTurns=0;
    float Scroll=0, DragStartScroll=0;
    int32 TargetSlot=0;
    float Stride() const { return bHorizontal ? 120.f : 66.f; }
    static int32 ItemAt(int32 Slot,int32 Count) { return ((Slot%Count)+Count)%Count-1; }
    bool bMap=false;
    bool bClosing=false, bChoosing=false;
    bool bHorizontal=false, bLeading=false;
    bool bPressed=false, bCanDrag=false, bDragged=false;
    FVector2D DragAnchor=FVector2D::ZeroVector;
    FBox2D Picker{ForceInit};
};

