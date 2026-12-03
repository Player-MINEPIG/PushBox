#include "Game/PBAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

USoundWave* UPBAudio::FindSound(FName Name)
{
    auto& Clip=Sounds.FindOrAdd(Name);
    if (!Clip) Clip=LoadObject<USoundWave>(nullptr,*(TEXT("/Game/PushBox/Audio/")+Name.ToString()));
    return Clip;
}

void UPBAudio::StartScore(const UObject* Context)
{
    if (!Context->GetWorld()->AllowAudioPlayback() || (IsValid(Music) && Music->IsPlaying())) return;
    if (auto* Clip=FindSound(TEXT("Drift")))
        Music=UGameplayStatics::SpawnSound2D(Context,Clip,.64f,1.f,0.f,nullptr,true,false);
}

void UPBAudio::Cue(const UObject* Context,FName Name)
{
    if (!Context->GetWorld()->AllowAudioPlayback()) return;
    auto* Instance=UGameplayStatics::GetGameInstance(Context);
    if (auto* Audio=Instance ? Instance->GetSubsystem<UPBAudio>() : nullptr)
        if (auto* Clip=Audio->FindSound(Name))
            UGameplayStatics::PlaySound2D(Context,Clip,.75f);
}

void UPBAudio::Deinitialize()
{
    if (IsValid(Music)) { Music->Stop(); Music->DestroyComponent(); }
    Music=nullptr;
    Sounds.Reset();
    Super::Deinitialize();
}
