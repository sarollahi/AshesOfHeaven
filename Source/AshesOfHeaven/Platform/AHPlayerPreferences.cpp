#include "Platform/AHPlayerPreferences.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* PreferenceSection = TEXT("/Script/AshesOfHeaven.PlayerPreferences");

	struct FFloatPreference
	{
		const TCHAR* Key;
		float Min;
		float Max;
		float Value;
		bool bLoaded = false;

		float Get()
		{
			if (!bLoaded && GConfig)
			{
				GConfig->GetFloat(PreferenceSection, Key, Value, GGameUserSettingsIni);
				Value = Sanitize(Value);
				bLoaded = true;
			}
			return Value;
		}

		void Set(float NewValue)
		{
			Value = Sanitize(NewValue);
			bLoaded = true;
			if (GConfig)
			{
				GConfig->SetFloat(PreferenceSection, Key, Value, GGameUserSettingsIni);
				GConfig->Flush(false, GGameUserSettingsIni);
			}
		}

		float Sanitize(float Raw) const
		{
			return FMath::IsFinite(Raw) ? FMath::Clamp(Raw, Min, Max) : Max;
		}
	};

	FFloatPreference GAHLookSensitivityPreference{ TEXT("LookSensitivity"), AHPlayerPreferences::MinLookSensitivity, AHPlayerPreferences::MaxLookSensitivity, 1.0f };
	FFloatPreference GAHFieldOfViewPreference{ TEXT("FieldOfView"), AHPlayerPreferences::MinFieldOfView, AHPlayerPreferences::MaxFieldOfView, AHPlayerPreferences::DefaultFieldOfView };
	FFloatPreference GAHReduceFlashesPreference{ TEXT("ReduceFlashes"), 0.0f, 1.0f, 0.0f };
	FFloatPreference GAHMasterVolumePreference{ TEXT("MasterVolume"), 0.0f, 1.0f, 1.0f };
}

float AHPlayerPreferences::GetLookSensitivity() { return GAHLookSensitivityPreference.Get(); }
void AHPlayerPreferences::SetLookSensitivity(float Value) { GAHLookSensitivityPreference.Set(Value); }

float AHPlayerPreferences::GetFieldOfView() { return GAHFieldOfViewPreference.Get(); }
void AHPlayerPreferences::SetFieldOfView(float Value) { GAHFieldOfViewPreference.Set(Value); }

float AHPlayerPreferences::GetMasterVolume() { return GAHMasterVolumePreference.Get(); }

void AHPlayerPreferences::SetMasterVolume(float Value)
{
	GAHMasterVolumePreference.Set(Value);
	ApplyMasterVolume();
}

bool AHPlayerPreferences::GetReduceFlashes() { return GAHReduceFlashesPreference.Get() >= 0.5f; }
void AHPlayerPreferences::SetReduceFlashes(bool bReduce) { GAHReduceFlashesPreference.Set(bReduce ? 1.0f : 0.0f); }

void AHPlayerPreferences::ApplyMasterVolume()
{
	if (!GEngine)
	{
		return;
	}
	// Invalid under -nosound, which is how the automation suite runs.
	if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
	{
		// Loudness is heard roughly logarithmically: with raw gain nearly all of the audible change
		// sits in the bottom fifth of the slider. Squaring spreads it out.
		Device->SetTransientPrimaryVolume(FMath::Square(GetMasterVolume()));
	}
}
