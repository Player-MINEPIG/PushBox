#include "Game/PBGameMode.h"
#include "Player/PBBox.h"
#include "UI/PBHUD.h"

APBGameMode::APBGameMode()
{
    DefaultPawnClass = APBBox::StaticClass();
    HUDClass = APBHUD::StaticClass();
}

