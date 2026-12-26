#include "Look/SilentRun.h"

#include "TheaterCommand.h"

#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Engine/Engine.h"
#include "ISubmixBufferListener.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"

#include <atomic>

namespace
{
	/** What is left of every sound: a thousandth. Not nothing, so that the engine still plays each one and its cost is whole. */
	constexpr float SilentShare = 0.001f;

	/** The loudest sample that may leave the mixer (one is as loud as it goes). Above it the device is muted outright. */
	constexpr float SilentMost = 0.01f;

	/** Measures what leaves the mixer; called on the mixer's own thread. */
	class FSilentEar final : public ISubmixBufferListener
	{
	public:
		virtual void OnNewSubmixBuffer(const USoundSubmix*, float* AudioData, int32 NumSamples, int32, const int32, double) override
		{
			float Top = 0.0f;
			for (int32 Index = 0; Index < NumSamples; ++Index)
			{
				Top = FMath::Max(Top, FMath::Abs(AudioData[Index]));
			}
			Buffers.fetch_add(1);
			if (Top > Loudest.load())
			{
				Loudest.store(Top);
			}
		}

		virtual const FString& GetListenerName() const override
		{
			static const FString EarName(TEXT("TheaterSilent"));
			return EarName;
		}

		std::atomic<float> Loudest{0.0f};
		std::atomic<int32> Buffers{0};
	};

	TSharedPtr<FSilentEar, ESPMode::ThreadSafe> Ear;
	FDelegateHandle EachFrame;
	FDelegateHandle AtTheEnd;
	double NextLine = 0.0;
	bool bListening = false;
	bool bMutedOutright = false;

	void HoldDown()
	{
		FAudioDeviceManager* Devices = GEngine ? GEngine->GetAudioDeviceManager() : nullptr;
		FAudioDevice* Main = GEngine ? GEngine->GetMainAudioDeviceRaw() : nullptr;
		if (!Devices || !Main)
		{
			return;
		}
		Devices->IterateOverAllDevices([](Audio::FDeviceId, FAudioDevice* Device)
		{
			if (Device)
			{
				Device->SetTransientPrimaryVolume(SilentShare);
			}
		});
		if (!bListening)
		{
			bListening = true;
			Ear = MakeShared<FSilentEar, ESPMode::ThreadSafe>();
			Main->RegisterSubmixBufferListener(Ear.ToSharedRef(), Main->GetMainSubmixObject());
			UE_LOG(LogTheater, Display, TEXT("Silent run: the sound is worked out whole and played at a thousandth of its loudness"));
		}
		const float Top = Ear->Loudest.load();
		if (Top > SilentMost && !bMutedOutright)
		{
			bMutedOutright = true;
			Main->SetDeviceMuted(true);
			UE_LOG(LogTheater, Error, TEXT("Silent run: a moment of %.4f left the mixer, more than %.2f: the device is muted outright, and what this run says of the sound's cost does not count"), Top, SilentMost);
		}
		const double Now = FPlatformTime::Seconds();
		if (Now >= NextLine)
		{
			NextLine = Now + 10.0;
			UE_LOG(LogTheater, Display, TEXT("Silent run: %d pieces mixed, the loudest moment so far %.6f of 1"), Ear->Buffers.load(), Top);
		}
	}

	void LetGo()
	{
		FAudioDevice* Main = GEngine ? GEngine->GetMainAudioDeviceRaw() : nullptr;
		if (Main && Ear.IsValid())
		{
			Main->UnregisterSubmixBufferListener(Ear.ToSharedRef(), Main->GetMainSubmixObject());
		}
		FCoreDelegates::OnBeginFrame.Remove(EachFrame);
		EachFrame.Reset();
	}
}

void SilentRun::Start()
{
	if (EachFrame.IsValid() || !FParse::Param(FCommandLine::Get(), TEXT("TheaterSilent")))
	{
		return;
	}
	EachFrame = FCoreDelegates::OnBeginFrame.AddStatic(&HoldDown);
	AtTheEnd = FCoreDelegates::OnEnginePreExit.AddStatic(&LetGo);
}

void SilentRun::Stop()
{
	if (AtTheEnd.IsValid())
	{
		FCoreDelegates::OnBeginFrame.Remove(EachFrame);
		FCoreDelegates::OnEnginePreExit.Remove(AtTheEnd);
		EachFrame.Reset();
		AtTheEnd.Reset();
	}
	Ear.Reset();
}
