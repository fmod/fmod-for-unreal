// Copyright (c), Firelight Technologies Pty, Ltd. 2023-2026.

#include "FMODAudioLinkInputClient.h"
#include "FMODAudioLinkComponent.h"
#include "FMODAudioLinkFactory.h"
#include "FMODAudioLinkLog.h"
#include "FMODEvent.h"

#include "FMODBlueprintStatics.h"
#include "FMODStudioModule.h"

#include "Async/Async.h"
#include "Templates/SharedPointer.h"
#include <inttypes.h>

class InputClientRef
{
public:
    TSharedRef<FFMODAudioLinkInputClient> InputClient;

    InputClientRef(TSharedRef<FFMODAudioLinkInputClient> InputSP)
        : InputClient(InputSP)
    {
    }
};

FMOD::Studio::System* GetStudioSystem()
{
    if (IFMODStudioModule::IsAvailable())
    {
        auto* StudioSystem = IFMODStudioModule::Get().GetStudioSystem(EFMODSystemContext::Runtime);
        if (!StudioSystem)
        {
            StudioSystem = IFMODStudioModule::Get().GetStudioSystem(EFMODSystemContext::Auditioning);
        }
        return StudioSystem;
    }
    return nullptr;
}

void FFMODAudioLinkInputClient::Register(const FName& NameOfProducingSource)
{
    const auto Name = NameOfProducingSource.GetPlainNameString();

    if (UNLIKELY(!Settings.IsValid()))
    {
        UE_LOG(LogFMODAudioLink, Warning, TEXT("FFMODAudioLinkInputClient::Register: FMODAudioLinkSettings are not valid."));
        return;
    }

    if (UNLIKELY(!GetStudioSystem()))
    {
        UE_LOG(LogFMODAudioLink, Warning, TEXT("FFMODAudioLinkInputClient::Register: Unable to get FMOD Studio System."));
        return;
    }

    AsyncTask(ENamedThreads::GameThread, []
        {
            const auto AudioDeviceManager = FAudioDeviceManager::Get();
            if (UNLIKELY(!AudioDeviceManager))
            {
                UE_LOG(LogFMODAudioLink, Warning, TEXT("FFMODAudioLinkInputClient::Register: No AudioDeviceManager at registration."));
                return;
            }
            const auto AudioDevice = AudioDeviceManager->GetActiveAudioDevice();
            if (UNLIKELY(!AudioDevice))
            {
                UE_LOG(LogFMODAudioLink, Warning, TEXT("FFMODAudioLinkInputClient::Register: No active AudioDevice at registration."));
                return;
            }
            UE_CLOG(UNLIKELY(AudioDevice->GetMaxChannels() == 0), LogFMODAudioLink, Verbose,
                TEXT("FMODAudioLink: The current AudioDevice %d has 0 MaxChannels. Consider setting AudioMaxChannels to a sensible value in the Engine config file's TargetSettings for your platform."),
                AudioDevice->DeviceID);

            UE_CLOG(!FFMODAudioLinkFactory::bHasSubmix,
                LogFMODAudioLink, Verbose, TEXT("FMODAudioLink: No initial submix got routed to AudioLink. Consider creating custom versions of global submixes in Project Settings Audio, and Enable Audio Link in their advanced settings."));
        });
}

void FFMODAudioLinkInputClient::Unregister()
{
    UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient::Unregister."));
    Stop();
    Release();
}

FFMODAudioLinkInputClient::FFMODAudioLinkInputClient(const FSharedFMODAudioLinkSettingsProxyPtr Settings, FName NameOfProducingSource)
    : Settings(Settings)
    , ProducerName(NameOfProducingSource)
{
    check(Settings.IsValid());
    Register(NameOfProducingSource);
}

void FFMODAudioLinkInputClient::CreateProgrammerSound(IBufferedAudioOutput::FBufferFormat Format)
{
    // Create the sound as early as possible so UE can start filling it with data
    FMOD::Studio::System* StudioSystem = GetStudioSystem();
    FMOD::System* CoreSystem = nullptr;
    if (!StudioSystem || StudioSystem->getCoreSystem(&CoreSystem) != FMOD_OK || !CoreSystem)
    {
        UE_LOG(LogFMODAudioLink, Warning, TEXT("FFMODAudioLinkInputClient::CreateProgrammerSound: No FMOD system available."));
        return;
    }
    
    TotalSamples = Offset = 0;

    const int TargetLatencyMs = FMath::Max<int>(1, Settings->GetTargetLatencyMs());
    const int SamplesPerBlock = Format.NumSamplesPerBlock / Format.NumChannels;

    TargetLatencySamples = FMath::RoundFromZero((TargetLatencyMs * 0.001f) * Format.NumSamplesPerSec);
    const int TargetLatencyBlocks = FMath::DivideAndRoundUp<int>(TargetLatencySamples, SamplesPerBlock);
    const int CapacityAligned = TargetLatencyBlocks * SamplesPerBlock * Format.NumChannels * 2;

    // Create sound info
    FMOD_CREATESOUNDEXINFO exinfo = {};
    exinfo.cbsize = sizeof(FMOD_CREATESOUNDEXINFO);
    exinfo.numchannels = Format.NumChannels;
    exinfo.defaultfrequency = Format.NumSamplesPerSec;
    exinfo.length = SoundLength = CapacityAligned * sizeof(float);
    exinfo.format = FMOD_SOUND_FORMAT_PCMFLOAT;
    exinfo.userdata = this;
    FMOD_MODE flags = FMOD_OPENUSER | FMOD_LOOP_NORMAL;

    FString sourceName = GetProducerName().ToString();
    FMOD_RESULT result = CoreSystem->createSound(
        TCHAR_TO_ANSI(*sourceName),
        flags,
        &exinfo,
        &ProgrammerSound
    );
    UE_LOG(LogFMODAudioLink, VeryVerbose, TEXT("CreateProgrammerSound: %s, NumChannels=%d, SampleRate=%d Hz, SoundLength=%d, TargetLatencyMs=%d, TargetLatencySamples=%d, Result = %d."), *sourceName, exinfo.numchannels, exinfo.defaultfrequency, SoundLength, TargetLatencyMs, TargetLatencySamples, result);

    if (result != FMOD_OK)
    {
        UE_LOG(LogFMODAudioLink, Error, TEXT("CreateSound failed: %s , Result = %d."), *sourceName, result);
    }
}

FFMODAudioLinkInputClient::~FFMODAudioLinkInputClient()
{
    Unregister();
}

void ReleaseProgrammerSound(FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES* props)
{
    if (props->sound)
    {
        UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient: Destroying programmer sound"));
        FMOD_RESULT Result = ((FMOD::Sound*)props->sound)->release();
        verifyfmod(Result);
    }
}

FMOD_RESULT F_CALL FFMODAudioLinkInputClient::EventCallback(FMOD_STUDIO_EVENT_CALLBACK_TYPE type, FMOD_STUDIO_EVENTINSTANCE* event, void* parameters)
{
    FMOD_RESULT result = FMOD_OK;
    FMOD::Studio::EventInstance* eventInstance = (FMOD::Studio::EventInstance*)event;

    InputClientRef* ClientRef;
    result = eventInstance->getUserData((void**)&ClientRef);
    FFMODAudioLinkInputClient* ConsumerPtr = &ClientRef->InputClient.Get();
    FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES* props = (FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES*)parameters;

    if (type == FMOD_STUDIO_EVENT_CALLBACK_CREATE_PROGRAMMER_SOUND)
    {
        // Sound was created in constructor
        // Pass the sound to FMOD
        props->sound = (FMOD_SOUND*)ConsumerPtr->ProgrammerSound;
        props->subsoundIndex = -1;
    }
    else if (type == FMOD_STUDIO_EVENT_CALLBACK_DESTROY_PROGRAMMER_SOUND)
    {
        if (ConsumerPtr->ProgrammerSound == (FMOD::Sound*)props->sound)
        {
            ConsumerPtr->ProgrammerSound = nullptr;
        }
        ReleaseProgrammerSound(props);
    }
    else if (type == FMOD_STUDIO_EVENT_CALLBACK_DESTROYED)
    {
        UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient: Event Destroyed: ClientRef = %p."), ClientRef);
        if (ClientRef)
        {
            delete ClientRef;
        }
    }

    return result;
}

void FFMODAudioLinkInputClient::SetupEvent(USceneComponent* InComponent)
{
    Stop();

    const auto LinkEvent = Settings->GetLinkEvent();

    auto SelfSP = AsShared();
    auto SetupEventLambda = [SelfSP, LinkEvent, InComponent]()
        {
            FMOD::Studio::EventInstance* EventInst = nullptr;
            FMOD::Studio::EventDescription* EventDesc = IFMODStudioModule::Get().GetEventDescription(LinkEvent.Get());
            if (!EventDesc || EventDesc->createInstance(&EventInst) != FMOD_OK || !EventInst)
            {
                UE_LOG(LogFMODAudioLink, Warning, TEXT("FFMODAudioLinkInputClient::SetupEvent: Unable to create an instance of the link event."));
                return;
            }
            EventDesc->is3D(&SelfSP->bIs3d);

            UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient::SetupEvent: SelfSP = %p, LinkEvent = %s, InComponent = %p."),
                &SelfSP, *LinkEvent.Get()->GetName(), &InComponent);

            FTransform EventTransform = InComponent ? InComponent->GetComponentTransform() : FTransform();
            FMOD_3D_ATTRIBUTES EventAttr = { { 0 } };
            FMODUtils::Assign(EventAttr, EventTransform);
            EventInst->set3DAttributes(&EventAttr);

            EventInst->setCallback(EventCallback, FMOD_STUDIO_EVENT_CALLBACK_CREATE_PROGRAMMER_SOUND | FMOD_STUDIO_EVENT_CALLBACK_DESTROY_PROGRAMMER_SOUND | FMOD_STUDIO_EVENT_CALLBACK_DESTROYED);
            EventInst->setUserData(new InputClientRef(SelfSP));

            SelfSP->EventInstance = EventInst;
        };

    Settings->IsEventDataLoaded() ? SetupEventLambda() : Settings->RegisterCallback(SetupEventLambda, IsLoadedHandle);
}

void FFMODAudioLinkInputClient::PlayEvent()
{
    if (bIs3d)
    {
        // delay start
        bShouldDelayStart = true;
        UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient::PlayEvent: Delaying start of 3D EventInstance."));
    }
    else
    {
        bShouldDelayStart = false;
        UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient::PlayEvent: Starting EventInstance."));
        EventInstance->start();
        bHasStarted = true;
    }
}

void FFMODAudioLinkInputClient::Stop()
{
    bShouldDelayStart = false;
    bHasStarted = false;

    if (EventInstance && EventInstance->isValid())
    {
        UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient::Stop: Stopping EventInstance."));
        EventInstance->stop(FMOD_STUDIO_STOP_ALLOWFADEOUT);
    }
}

void FFMODAudioLinkInputClient::Release()
{
    if (IsLoadedHandle.IsValid())
    {
        Settings->UnRegisterCallback(IsLoadedHandle);
        IsLoadedHandle.Reset();
    }

    if (EventInstance && EventInstance->isValid())
    {
        EventInstance->release();
        EventInstance = nullptr;
    }
}

void FFMODAudioLinkInputClient::UpdateWorldState(const FWorldState& InParams)
{
    if (EventInstance && EventInstance->isValid())
    {
        const FTransform& T = InParams.WorldTransform;
        FMOD_3D_ATTRIBUTES attr = { { 0 } };
        FMODUtils::Assign(attr, T);

        // TODO: velocity

        EventInstance->set3DAttributes(&attr);
        if (bShouldDelayStart)
        {
            EventInstance->start();
            UE_LOG(LogFMODAudioLink, Verbose, TEXT("FFMODAudioLinkInputClient::UpdateWorldState: Starting EventInstance."));
            bShouldDelayStart = false;
            bHasStarted = true;
        }
    }
}

// Used with FMODAudioLinkSourcePushed
bool FFMODAudioLinkInputClient::ConsumeSamples(const float* Data, int32 NumSamples)
{
    void* part1 = nullptr;
    void* part2 = nullptr;
    unsigned int length1 = 0;
    unsigned int length2 = 0;

    const unsigned int bytesPerSample = sizeof(float);

    if (ProgrammerSound)
    {
        FMOD_RESULT result = ProgrammerSound->lock(
            Offset,
            NumSamples * bytesPerSample,
            &part1, &part2, &length1, &length2);

        FMemory::Memcpy(part1, Data, length1);

        if (length2 > 0)
        {
            FMemory::Memcpy(part2, reinterpret_cast<const uint8*>(Data) + length1, length2);
        }
        ProgrammerSound->unlock(part1, part2, length1, length2);
        TotalSamples += NumSamples;

        UE_LOG(LogFMODAudioLink, VeryVerbose,
            TEXT("FFMODAudioLinkInputClient::ConsumeSamples: NumSamplesReceived=%d, SamplesRequested=%d, OffsetInBytes=%d, TotalSamplesReceived=%d This=0x%p"),
            NumSamples, (length1 + length2) / bytesPerSample, Offset, TotalSamples, this);
        Offset = (Offset + NumSamples * bytesPerSample) % SoundLength;

        if (!bHasStarted && TotalSamples >= TargetLatencySamples)
        {
            UE_LOG(LogFMODAudioLink, Verbose, TEXT("ConsumeSamples::PlayEvent : Offset = %d, TotalSamples = %d, TargetLatencySamples = %d."), Offset, TotalSamples, TargetLatencySamples);
            PlayEvent();
        }

        return true;
    }
    return false;
}
