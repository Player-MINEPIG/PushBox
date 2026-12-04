#pragma once
#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/PBScreen.h"
#include "UI/PBHUD.h"

namespace PBWidgetTest
{
    // Follow the actual Designer layout, including anchors, DPI and render transforms.
    inline bool Click(APBHUD& HUD,APBBox& Box,FName Name)
    {
        TArray<UUserWidget*> Pages;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&HUD,Pages,UPBScreen::StaticClass(),true);
        for (auto* Page:Pages)
        {
            if (!Page->IsVisible()) continue;
            auto* Widget=Page->GetWidgetFromName(Name);
            if (!Widget || !Widget->IsVisible()) continue;
            const FGeometry& Geometry=Widget->GetCachedGeometry();
            FVector2D Pixel,Viewport;
            USlateBlueprintLibrary::LocalToViewport(&HUD,Geometry,Geometry.GetLocalSize()*.5,Pixel,Viewport);
            return HUD.Click(Pixel,Box);
        }
        return false;
    }
}
#endif
