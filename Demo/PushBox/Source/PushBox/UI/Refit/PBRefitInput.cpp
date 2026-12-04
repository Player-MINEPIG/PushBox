#include "UI/PBHUD.h"
#include "Player/PBBox.h"
#include "GameFramework/PlayerController.h"

void APBHUD::OpenRefit()
{
    const auto* Box=Cast<APBBox>(GetOwningPawn());
    if (!Box || !Box->CanRefit() || (Overlay!=EOverlay::None && Overlay!=EOverlay::Menu)) return;
    Station=FPBRefitSession{};
    Buttons.Reset();
    Overlay=EOverlay::Refit;
}

void APBHUD::AdvanceRefit(APBBox& Box,float Dt)
{
    Station.Flight=FMath::FInterpConstantTo(Station.Flight,Station.bClosing ? 0.f : 1.f,Dt,1.65f);
    Station.Focus=FMath::FInterpConstantTo(Station.Focus,Station.bChoosing ? 1.f : 0.f,Dt,2.7f);
    if (!(Station.bPressed && Station.bDragged))
        Station.Scroll=FMath::Lerp(Station.Scroll,float(Station.TargetSlot),1.f-FMath::Exp(-18.f*Dt));
    if (!Station.bChoosing && Station.Focus<=0) Station.Face=INDEX_NONE;
    Box.PresentRefit(Station.Flight,Station.Focus,Station.Face);
    if (Station.bClosing && Station.Flight<=0)
    {
        Overlay=EOverlay::None;
        Buttons.Reset();
    }
}

void APBHUD::ChooseRefitFace(int32 Face)
{
    if (!IsRefitting() || Station.bClosing || Station.bChoosing || Station.Focus>0 || Station.Flight<.98f || Face<0 || Face>=6) return;
    const auto* Box=Cast<APBBox>(GetOwningPawn());
    if (!Box || !Box->CanRefit()) return;
    Station.Face=Face;
    Station.Choice=Box->Inventory()->OnFace(Face);
    Station.MountTurns=Station.Choice>=0 ? Box->Inventory()->Items()[Station.Choice].MountTurns : 0;
    Station.Scroll=Station.TargetSlot=Station.Choice+1;
    const FVector Out=Box->FaceNormal(Face);
    Station.bHorizontal=FMath::Abs(Out.Z)>.5;
    if (Station.bHorizontal) Station.bLeading=Out.Z>0;
    else
    {
        const FRotator Camera(0,Box->CameraYaw(),0);
        const FVector DisplayDirection=Box->RefitPoint(APBBox::Normal(Face))-Box->RefitPoint(FVector::ZeroVector);
        Station.bLeading=FVector::DotProduct(DisplayDirection,Camera.RotateVector(FVector::RightVector))<0;
    }
    Station.bChoosing=true;
    Buttons.Reset();
}

void APBHUD::CycleRefit(int32 Delta)
{
    SelectRefitSlot(Station.TargetSlot+Delta);
}

void APBHUD::SelectRefitSlot(int32 Slot)
{
    auto* Box=Cast<APBBox>(GetOwningPawn());
    if (!Box || !IsRefitting() || !Station.bChoosing || Station.bClosing) return;
    const int32 Count=Box->Inventory()->Items().Num()+1;
    const int32 Item=FPBRefitSession::ItemAt(Slot,Count);
    Station.TargetSlot=Count<3 ? Item+1 : Slot;
    if (Item==Station.Choice) return;
    Station.Choice=Item;
    Station.MountTurns=Item>=0 ? Box->Inventory()->Items()[Item].MountTurns : 0;
    Box->DressFaces(Station.Face,Item,Station.MountTurns);
}

void APBHUD::TurnMount(APBBox& Box,int32 Delta)
{
    if (!Station.bChoosing || Station.Choice<0 || !Box.Inventory()->Items()[Station.Choice].Spec()->IsA<UPBRoller>()) return;
    Station.MountTurns=(Station.MountTurns+4+Delta)%4;
    Box.DressFaces(Station.Face,Station.Choice,Station.MountTurns);
}

void APBHUD::AcceptRefit()
{
    auto* Box=Cast<APBBox>(GetOwningPawn());
    if (!Box || !IsRefitting() || !Station.bChoosing) return;
    const int32 Old=Box->Inventory()->OnFace(Station.Face);
    if (Station.Choice!=Old)
    {
        if (Station.Choice==INDEX_NONE) Box->Fit(Old,INDEX_NONE);
        else Box->Fit(Station.Choice,Station.Face);
    }
    if (Station.Choice>=0) Box->AlignRoller(Station.Choice,Station.MountTurns);
    Back();
}

void APBHUD::ReadRefitInput(APlayerController& PC,APBBox& Box)
{
    if (Station.bClosing) return;
    if (PC.WasInputKeyJustPressed(EKeys::Escape) || PC.WasInputKeyJustPressed(EKeys::Tab))
    {
        Station.bPressed=false;
        Back();
        return;
    }
    if (Station.bMap)
    {
        if (PC.WasInputKeyJustReleased(EKeys::LeftMouseButton)) Back();
        return;
    }
    if (Station.bChoosing)
    {
        if (PC.WasInputKeyJustPressed(EKeys::Q)) TurnMount(Box,-1);
        if (PC.WasInputKeyJustPressed(EKeys::E)) TurnMount(Box,1);
        if (PC.WasInputKeyJustPressed(EKeys::Enter)) { AcceptRefit(); return; }
        const FKey Prev=Station.bHorizontal ? EKeys::A : EKeys::W;
        const FKey Next=Station.bHorizontal ? EKeys::D : EKeys::S;
        if (PC.WasInputKeyJustPressed(Prev) || PC.WasInputKeyJustPressed(EKeys::MouseScrollUp)) CycleRefit(-1);
        if (PC.WasInputKeyJustPressed(Next) || PC.WasInputKeyJustPressed(EKeys::MouseScrollDown)) CycleRefit(1);
    }
    float X,Y;
    if (!PC.GetMousePosition(X,Y)) { Station.bPressed=false; return; }
    const FVector2D Cursor(X,Y);
    if (PC.WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        Station.bPressed=true;
        Station.bDragged=false;
        Station.bCanDrag=Station.bChoosing && Station.Picker.IsInsideOrOn(Cursor);
        Station.DragAnchor=Cursor;
        Station.DragStartScroll=Station.Scroll;
    }
    if (Station.bPressed && Station.bCanDrag)
    {
        const FVector2D Axis=Station.bHorizontal ? FVector2D(1,0) : FVector2D(0,1);
        const double Distance=FVector2D::DotProduct(Cursor-Station.DragAnchor,Axis);
        if (Station.bDragged || FMath::Abs(Distance)>5.*Scale)
        {
            Station.bDragged=true;
            Station.Scroll=Station.DragStartScroll-Distance/(Station.Stride()*Scale);
            const int32 Count=Box.Inventory()->Items().Num()+1;
            if (Count<3) Station.Scroll=FMath::Clamp(Station.Scroll,0.f,float(Count-1));
            SelectRefitSlot(FMath::RoundToInt(Station.Scroll));
        }
    }
    if (PC.WasInputKeyJustReleased(EKeys::LeftMouseButton) && Station.bPressed)
    {
        Station.bPressed=false;
        if (!Station.bDragged) Click(Cursor,Box);
    }
}

