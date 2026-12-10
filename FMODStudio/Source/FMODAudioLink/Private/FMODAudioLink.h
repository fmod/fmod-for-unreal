// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#pragma once

#include "IAudioLink.h"
#include "AudioDevice.h"
#include "IBufferedAudioOutput.h"
#include "FMODAudioLinkInputClient.h"
#include "FMODSubmixListener.h"
#include "FMODSourceListener.h"

//* AudioLink Instance, a container holding shared pointers for lifetime management. */
struct FFMODAudioLink : IAudioLink
{
    TSharedPtr<FFMODSubmixListener> SubmixListener = nullptr;
    TSharedPtr<FFMODSourceListener> SourceListener = nullptr;

    FSharedFMODAudioLinkInputClientPtr ConsumerSP;

    FAudioDevice* AudioDevice;

    FFMODAudioLink(const TSharedPtr<FFMODSubmixListener>& InProducerSP, const FSharedFMODAudioLinkInputClientPtr& InConsumerSP, FAudioDevice* InAudioDevice = nullptr)
        : SubmixListener(InProducerSP)
        , ConsumerSP(InConsumerSP)
        , AudioDevice(InAudioDevice)
    {}

    FFMODAudioLink(const TSharedPtr<FFMODSourceListener>& InProducerSP, const FSharedFMODAudioLinkInputClientPtr& InConsumerSP, FAudioDevice* InAudioDevice = nullptr)
        : SourceListener(InProducerSP)
        , ConsumerSP(InConsumerSP)
        , AudioDevice(InAudioDevice)
    {}

    virtual ~FFMODAudioLink() override
    {
        if (ConsumerSP.IsValid())
        {
            ConsumerSP->Stop();
            ConsumerSP->Release();
        }
    }
};