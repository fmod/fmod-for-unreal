// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#pragma once

#include "FMODAudioLinkSettings.h"
#include "IAudioLink.h"
#include "IAudioLinkFactory.h"
#include "IBufferedAudioOutput.h"
#include "Templates/SharedPointer.h"

#include "fmod_studio.hpp"

class FFMODAudioLinkInputClient : public TSharedFromThis<FFMODAudioLinkInputClient, ESPMode::ThreadSafe>
{
public:
    FFMODAudioLinkInputClient(const FSharedFMODAudioLinkSettingsProxyPtr InSettings, FName InNameOfProducingSource = {});
    virtual ~FFMODAudioLinkInputClient();

    /// Used by all Audio Link sources.
    /// Optional component parameter that is used with the FMODAudioLinkComponent.
    void SetupEvent(USceneComponent* InComponent = nullptr);
    void PlayEvent();
    void Stop();
    void Release();
    void CreateProgrammerSound(IBufferedAudioOutput::FBufferFormat Format);

    struct FWorldState
    {
        FTransform WorldTransform;
    };

    void UpdateWorldState(const FWorldState&);
    bool ConsumeSamples(const float* Data, int32 NumSamples);

    FName GetProducerName() const { return ProducerName; }

private:
    void Register(const FName& NameOfProducingSource);
    void Unregister();

    FMOD_RESULT static EventCallback(FMOD_STUDIO_EVENT_CALLBACK_TYPE type, FMOD_STUDIO_EVENTINSTANCE* event, void* parameters);

    FSharedFMODAudioLinkSettingsProxyPtr Settings;

    FMOD::Studio::EventInstance* EventInstance = nullptr;
    FMOD::Sound* ProgrammerSound = nullptr;
    bool bShouldDelayStart = 0;

    unsigned int SoundLength = 0;

    FName ProducerName;
    FDelegateHandle IsLoadedHandle;
    bool bIs3d = 0;
    int Offset = 0;
    uint32 TotalSamples = 0;

    bool bHasStarted = false;
    uint32 TargetLatencySamples = 0;
};

using FSharedFMODAudioLinkInputClientPtr = TSharedPtr<FFMODAudioLinkInputClient, ESPMode::ThreadSafe>;