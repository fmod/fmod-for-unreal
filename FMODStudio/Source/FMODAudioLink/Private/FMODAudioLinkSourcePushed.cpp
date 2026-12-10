// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#include "FMODAudioLinkSourcePushed.h"
#include "FMODAudioLinkInputClient.h"
#include "FMODAudioLinkLog.h"
#include "FMODAudioLinkSettings.h"

#include "Async/Async.h"

#include "FMODEvent.h"

FFMODAudioLinkSourcePushed::FFMODAudioLinkSourcePushed(const IAudioLinkFactory::FAudioLinkSourcePushedCreateArgs& InArgs, IAudioLinkFactory* InFactory)
    : CreateArgs(InArgs)
{
    const FFMODAudioLinkSettingsProxy* FMODSettingsSP = static_cast<FFMODAudioLinkSettingsProxy*>(InArgs.Settings.Get());

    IBufferedAudioOutput::FBufferFormat Format = {};
    Format.NumSamplesPerBlock = CreateArgs.NumFramesPerBuffer;
    Format.NumChannels = CreateArgs.NumChannels;
    Format.NumSamplesPerSec = CreateArgs.SampleRate;

    ConsumerSP = MakeShared<FFMODAudioLinkInputClient, ESPMode::ThreadSafe>(StaticCastSharedPtr<FFMODAudioLinkSettingsProxy>(CreateArgs.Settings), CreateArgs.OwnerName);
    ConsumerSP->CreateProgrammerSound(Format);

    UE_LOG(LogFMODAudioLink, Verbose,
        TEXT("FFMODAudioLinkSourcePushed::Ctor() Name=%s, Consumer=0x%p, TargetLatency=%d ms, PlayEvent=%s, TotalFramesForSource=%d, This=0x%p"),
        *CreateArgs.OwnerName.GetPlainNameString(),
        ConsumerSP.Get(), FMODSettingsSP->GetTargetLatencyMs(), *FMODSettingsSP->GetLinkEvent()->GetName(),
        CreateArgs.TotalNumFramesInSource, this);
}

FFMODAudioLinkSourcePushed::~FFMODAudioLinkSourcePushed()
{
    UE_LOG(LogFMODAudioLink, Verbose,
        TEXT("FFMODAudioLinkSourcePushed::Dtor() Name=%s, Consumer=0x%p, ReceivedFrames=%d/%d, This=0x%p"),
        *CreateArgs.OwnerName.GetPlainNameString(), ConsumerSP.Get(), NumFramesReceivedSoFar,
        CreateArgs.TotalNumFramesInSource, this);

    if (ConsumerSP.IsValid())
    {
        ConsumerSP->Stop();
        ConsumerSP->Release();
    }
}

void FFMODAudioLinkSourcePushed::OnNewBuffer(const FOnNewBufferParams& InArgs)
{
    NumFramesReceivedSoFar += InArgs.Buffer.Num();
    NumFramesReceivedSoFar %= CreateArgs.TotalNumFramesInSource;

    UE_LOG(LogFMODAudioLink, VeryVerbose,
        TEXT("FFMODAudioLinkSourcePushed::OnNewBuffer() Name=%s, Consumer=0x%p, SourceID=%d, ReceivedFrames=%d/%d, BufferSize=%d, NumFramesPushed=%d, This=0x%p"),
        *CreateArgs.OwnerName.GetPlainNameString(), ConsumerSP.Get(), SourceId, NumFramesReceivedSoFar,
        CreateArgs.TotalNumFramesInSource, InArgs.Buffer.Num(), NumFramesPushed, this);

    if (SourceId == INDEX_NONE)
    {
        SourceId = InArgs.SourceId;
        ConsumerSP->SetupEvent();
    }

    if (ConsumerSP->ConsumeSamples(InArgs.Buffer.GetData(), InArgs.Buffer.Num()))
    {
        NumFramesPushed += InArgs.Buffer.Num();
    }
}

void FFMODAudioLinkSourcePushed::OnSourceDone(const int32 InSourceId)
{
    UE_LOG(LogFMODAudioLink, Verbose,
        TEXT("FFMODAudioLinkSourcePushed::OnSourceDone() Name=%s, Consumer=0x%p, ReceivedFrames=%d/%d, This=0x%p"),
        *CreateArgs.OwnerName.GetPlainNameString(), ConsumerSP.Get(), NumFramesReceivedSoFar,
        CreateArgs.TotalNumFramesInSource, this);

    check(SourceId == InSourceId);
    SourceId = INDEX_NONE;
    ConsumerSP->Stop();
}

void FFMODAudioLinkSourcePushed::OnSourceReleased(const int32 InSourceId)
{
    UE_LOG(LogFMODAudioLink, Verbose,
        TEXT("FFMODAudioLinkSourcePushed::OnSourceReleased() Name=%s, Consumer=0x%p, ReceivedFrames=%d/%d, This=0x%p"),
        *CreateArgs.OwnerName.GetPlainNameString(), ConsumerSP.Get(), NumFramesReceivedSoFar,
        CreateArgs.TotalNumFramesInSource, this);
}

// Called by the AudioThread, not the AudioRenderThread
void FFMODAudioLinkSourcePushed::OnUpdateWorldState(const FOnUpdateWorldStateParams& InParams)
{
    FFMODAudioLinkInputClient::FWorldState UpdateParams;
    UpdateParams.WorldTransform = InParams.WorldTransform;
    ConsumerSP->UpdateWorldState(UpdateParams);
}
