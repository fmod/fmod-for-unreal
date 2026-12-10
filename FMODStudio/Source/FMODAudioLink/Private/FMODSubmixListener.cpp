// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#include "FMODSubmixListener.h"
#include "AudioDevice.h"
#include "FMODAudioLinkLog.h"

static Audio::FDeviceId InvalidAudioDeviceId = static_cast<Audio::FDeviceId>(INDEX_NONE);


FFMODSubmixListener::FFMODSubmixListener(TWeakPtr<FFMODAudioLinkInputClient> InConsumer, bool InZeroInputBuffer, FName InName)
    : bZeroInputBuffer(InZeroInputBuffer),
    Name(InName.ToString()),
    Consumer(InConsumer)
{
}

FFMODSubmixListener::~FFMODSubmixListener()
{
}

void FFMODSubmixListener::OnNewSubmixBuffer(const USoundSubmix* OwningSubmix, float* AudioData, int32 InNumSamples, int32 InNumChannels, const int32 InSampleRate, double AudioClock)
{
    TSharedPtr<FFMODAudioLinkInputClient> Pinned{ Consumer.Pin() };
    if (Pinned.IsValid())
    {
        if (!IsFormatKnown)
        {
            IBufferedAudioOutput::FBufferFormat Format = {};
            Format.NumChannels = InNumChannels;
            Format.NumSamplesPerSec = InSampleRate;
            Format.NumSamplesPerBlock = InNumSamples;

            UE_LOG(LogFMODAudioLink, VeryVerbose, TEXT("FFMODSubmixListener::OnNewSubmixBuffer : CreateProgrammerSound with format : NumSamples = %d, NumChannels = %d, SampleRate = %d."), InNumSamples, InNumChannels, InSampleRate);

            Pinned->CreateProgrammerSound(Format);
            IsFormatKnown = true;
        }

        if (IsFormatKnown)
        {
            Pinned->ConsumeSamples(AudioData, InNumSamples);
            UE_LOG(LogFMODAudioLink, VeryVerbose, TEXT("FFMODSubmixListener::OnNewSubmixBuffer : Send data to FMODAudioLinkInputClient : NumSamples = %d, NumChannels = %d, SampleRate = %d."), InNumSamples, InNumChannels, InSampleRate);
        }

        if (bZeroInputBuffer)
        {
            FMemory::Memzero(AudioData, sizeof(float) * InNumSamples);
        }
    }
}

bool FFMODSubmixListener::IsRenderingAudio() const
{
    return bStarted;
}

void FFMODSubmixListener::Start(FAudioDevice* InAudioDevice, USoundSubmix& InSubmix)
{
    if (ensure(InAudioDevice))
    {
        if (TrySetStartedFlag())
        {
            DeviceId = InAudioDevice->DeviceID;
            InAudioDevice->RegisterSubmixBufferListener(AsShared(), InSubmix);
        }
    }
}

void FFMODSubmixListener::Stop(FAudioDevice* InAudioDevice, USoundSubmix& InSubmix)
{
    if (ensure(InAudioDevice && InAudioDevice->DeviceID == DeviceId))
    {
        if (TryUnsetStartedFlag() && ensure(DeviceId != InvalidAudioDeviceId))
        {
            DeviceId = InvalidAudioDeviceId;
            InAudioDevice->UnregisterSubmixBufferListener(AsShared(), InSubmix);
        }
    }
}

bool FFMODSubmixListener::TrySetStartedFlag()
{
    // We expect not to be started.
    bool bExpected = false;
    bool bDesired = true;
    return bStarted.compare_exchange_strong(bExpected, bDesired);
}

bool FFMODSubmixListener::TryUnsetStartedFlag()
{
    // We expect be started.
    bool bExpected = true;
    bool bDesired = false;
    return bStarted.compare_exchange_strong(bExpected, bDesired);
}
