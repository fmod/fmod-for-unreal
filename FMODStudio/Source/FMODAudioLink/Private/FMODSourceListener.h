// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#pragma once

#include "AudioDevice.h"
#include "FMODAudioLinkInputClient.h"

// Based on the BufferedSourceListener.h
class FFMODSourceListener : public ISourceBufferListener
{
public:
    FFMODSourceListener(TWeakPtr<FFMODAudioLinkInputClient> InConsumer, TWeakObjectPtr<UAudioComponent> InAudioComponent, FName InName);
    virtual ~FFMODSourceListener();

    bool Start(FAudioDevice* InDevice);

    /** Stop the buffer by unregistering the buffer listener */
    void Stop(FAudioDevice* InDevice);

    //~ Begin ISourceBufferListener
    void OnNewBuffer(const ISourceBufferListener::FOnNewBufferParams& InParams) override;
    void OnSourceReleased(const int32 SourceId) override;
    //~ End ISourceBufferListener
private:

    bool TrySetStartedFlag();
    bool TryUnsetStartedFlag();
    bool TrySetStoppingFlag();
    bool IsStartedNonAtomic() const;

    /** Atomic flag we've been started */
    std::atomic<bool> bStarted;

    /** Atomic flag we've been told to stop */
    std::atomic<bool> bStopping;

    std::atomic<int32> CurrentSourceId = INDEX_NONE;
    TWeakPtr<FFMODAudioLinkInputClient> Consumer;

    TWeakObjectPtr<UAudioComponent> AudioComponent;
    bool IsFormatKnown = false;
    FName Name;
};
