// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.
#pragma once

#include "FMODAudioLinkInputClient.h"
#include "ISubmixBufferListener.h"

// Based on the BufferedSubmixListener.h
class FFMODSubmixListener : public ISubmixBufferListener
{
public:
    FFMODSubmixListener(TWeakPtr<FFMODAudioLinkInputClient> InConsumer, bool InZeroInputBuffer, FName InName);

    // ISubmixBufferListener
    virtual ~FFMODSubmixListener();
    void OnNewSubmixBuffer(const USoundSubmix* OwningSubmix, float* AudioData, int32 NumSamples, int32 NumChannels, const int32 SampleRate, double AudioClock) override;
    bool IsRenderingAudio() const override;
    // ISubmixBufferListener

    // FBufferedListenerBase behavior taken from FBufferedSubmixListener
    void Start(FAudioDevice* InAudioDevice, USoundSubmix* InSubmix);
    void Stop(FAudioDevice* InAudioDevice, USoundSubmix* InSubmix);

private:
    bool TrySetStartedFlag();
    bool TryUnsetStartedFlag();

    Audio::FDeviceId DeviceId;
    bool bZeroInputBuffer = false;
    FName Name;

    /** Atomic flag we've been started */
    std::atomic<bool> bStarted;

    /** Atomic flag we've been told to stop */
    std::atomic<bool> bStopping;
    // FBufferedListenerBase behavior taken from FBufferedSubmixListener

    TWeakPtr<FFMODAudioLinkInputClient> Consumer;

    bool IsFormatKnown = false;
};