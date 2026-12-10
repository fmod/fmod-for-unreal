// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#include "FMODSourceListener.h"
#include "FMODAudioLinkLog.h"

/** Source Listener. */
FFMODSourceListener::FFMODSourceListener(TWeakPtr<FFMODAudioLinkInputClient> InConsumer, TWeakObjectPtr<UAudioComponent> InAudioComponent, FName InName)
    : Consumer(InConsumer),
    AudioComponent(InAudioComponent),
    Name(InName)
{
}

FFMODSourceListener::~FFMODSourceListener()
{
    // No need to stop as its only record keeping and nothing to unregister.
}

bool FFMODSourceListener::Start(FAudioDevice*)
{
    return TrySetStartedFlag();
}

void FFMODSourceListener::Stop(FAudioDevice*)
{
    TrySetStoppingFlag();
    TryUnsetStartedFlag();
}

/** AUDIO MIXER THREAD. When a source is finished and returned to the pool, this call will be called. */
void FFMODSourceListener::OnSourceReleased(const int32 InSourceId)
{
    if (InSourceId == CurrentSourceId)
    {
        // Reset our source id.
        CurrentSourceId = INDEX_NONE;

        TSharedPtr<FFMODAudioLinkInputClient> Pinned{ Consumer.Pin() };
        if (Pinned.IsValid())
        {
            Pinned->Stop();
        }

        // Mark us stopping.
        Stop(nullptr);
    }
}

/** AUDIO MIXER THREAD. New Audio buffers from the active sources enter here. */
void FFMODSourceListener::OnNewBuffer(const ISourceBufferListener::FOnNewBufferParams& InParams)
{
    if (IsStartedNonAtomic())
    {
        TSharedPtr<FFMODAudioLinkInputClient> Pinned{ Consumer.Pin() };
        if (Pinned.IsValid())
        {
            // Make sure caller is sane.
            check(InParams.AudioData);
            check(InParams.NumChannels > 0);
            check(InParams.NumSamples > 0);
            check(InParams.SampleRate > 0);
            check(InParams.SourceId >= 0);

            if (!IsFormatKnown)
            {
                IBufferedAudioOutput::FBufferFormat Format = {};
                Format.NumChannels = InParams.NumChannels;
                Format.NumSamplesPerSec = InParams.SampleRate;
                Format.NumSamplesPerBlock = InParams.NumSamples;
                Pinned->CreateProgrammerSound(Format);
                Pinned->SetupEvent();
                IsFormatKnown = true;
            }

            // Multiple sources can call this same instance, so make sure we're only listening to one.
            int32 OriginalCurrentSourceId = CurrentSourceId.load(std::memory_order_relaxed);
            if (OriginalCurrentSourceId == INDEX_NONE)
            {
                // Exchange CurrentSourceId, which is INDEX_NONE with InSourceId  (unless another thread beats us to it). 
                int32 NotSetSourceId = INDEX_NONE;
                if (!CurrentSourceId.compare_exchange_strong(/* expected */ NotSetSourceId, /* desired */ InParams.SourceId, std::memory_order_relaxed))
                {
                    return;
                }
            }
            if (IsFormatKnown)
            {
                Pinned->ConsumeSamples(InParams.AudioData, InParams.NumSamples);
            }
        }
    }
}

bool FFMODSourceListener::TrySetStartedFlag()
{
    // We expect not to be started.
    bool bExpected = false;
    bool bDesired = true;
    return bStarted.compare_exchange_strong(bExpected, bDesired);
}

bool FFMODSourceListener::TryUnsetStartedFlag()
{
    // We expect be started.
    bool bExpected = true;
    bool bDesired = false;
    return bStarted.compare_exchange_strong(bExpected, bDesired);
}

bool FFMODSourceListener::TrySetStoppingFlag()
{
    bool bExpected = false;
    bool bDesired = true;
    return bStopping.compare_exchange_strong(bExpected, bDesired);
}

bool FFMODSourceListener::IsStartedNonAtomic() const
{
    return bStarted;
}