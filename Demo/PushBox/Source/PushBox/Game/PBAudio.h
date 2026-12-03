#pragma once
#include "Subsystems/GameInstanceSubsystem.h"
#include "PBAudio.generated.h"

class USoundWave;
class UAudioComponent;

UCLASS()
class UPBAudio : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void StartScore(const UObject* Context);
    static void Cue(const UObject* Context,FName Name);
    virtual void Deinitialize() override;
private:
    UPROPERTY() TObjectPtr<UAudioComponent> Music;
    UPROPERTY() TMap<FName,TObjectPtr<USoundWave>> Sounds;
    USoundWave* FindSound(FName Name);
};
