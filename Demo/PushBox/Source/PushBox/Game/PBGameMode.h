#pragma once
#include "GameFramework/GameModeBase.h"
#include "PBGameMode.generated.h"

UCLASS(Config=Game)
class PUSHBOX_API APBGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APBGameMode();
    UPROPERTY(Config, EditDefaultsOnly, Category="Campaign") TSoftObjectPtr<class UPBCampaign> ActiveCampaign;
};

