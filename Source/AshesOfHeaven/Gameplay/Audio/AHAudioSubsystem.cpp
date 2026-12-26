#include "Gameplay/Audio/AHAudioSubsystem.h"

#include "AshesOfHeaven.h"
#include "Gameplay/Audio/AHAudioPaletteData.h"
#include "Gameplay/Audio/AHAudioSettings.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Chapter/AHChapterTypes.h"
#include "Gameplay/Chapter/AHDialogueSubsystem.h"
#include "Platform/AHPlayerPreferences.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

void UAHAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UAHAudioSettings* Settings = GetDefault<UAHAudioSettings>();
	const FSoftObjectPath PalettePath = Settings && Settings->DefaultPalette.IsValid()
		? Settings->DefaultPalette
		: FSoftObjectPath(TEXT("/Game/Ashes/Audio/DA_AudioPalette_Default.DA_AudioPalette_Default"));
	AudioPalette = Cast<UAHAudioPaletteData>(PalettePath.TryLoad());
	bAudioPaletteReady = AudioPalette != nullptr;
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase4.2][Audio] palette=%s authored=%s"),
		*PalettePath.ToString(), bAudioPaletteReady ? TEXT("ready") : TEXT("missing"));

}

void UAHAudioSubsystem::Deinitialize()
{
	if (GetWorld())
	{
		if (UAHDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UAHDialogueSubsystem>())
		{
			Dialogue->OnLineChanged.RemoveDynamic(this, &UAHAudioSubsystem::HandleDialogueLine);
			Dialogue->OnSequenceComplete.RemoveDynamic(this, &UAHAudioSubsystem::HandleDialogueComplete);
		}
		if (GetWorld()->GetGameInstance())
		{
			if (UAHChapterSubsystem* Chapter = GetWorld()->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>())
			{
				Chapter->OnStageChanged.RemoveDynamic(this, &UAHAudioSubsystem::HandleChapterStageChanged);
			}
		}
	}
	if (ActiveEnvironmentComponent) ActiveEnvironmentComponent->Stop();
	if (FadingEnvironmentComponent) FadingEnvironmentComponent->Stop();
	ActiveEnvironmentComponent = nullptr;
	FadingEnvironmentComponent = nullptr;
	ActiveEnvironmentId = NAME_None;
	AudioPalette = nullptr;
	ResolvedCues.Reset();
	bAudioPaletteReady = false;
	Super::Deinitialize();
}

void UAHAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (IsRunningCommandlet() || InWorld.WorldType == EWorldType::EditorPreview)
	{
		return;
	}
	AHPlayerPreferences::ApplyMasterVolume();
	if (UAHChapterSubsystem* Chapter = InWorld.GetGameInstance() ? InWorld.GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
	{
		// The game instance is attached by BeginPlay, but may not exist at Initialize.
		Chapter->OnStageChanged.AddUniqueDynamic(this, &UAHAudioSubsystem::HandleChapterStageChanged);
		HandleChapterStageChanged(Chapter->GetStage());
	}
	else
	{
		HandleChapterStageChanged(EAHChapterStage::ErebusOpening);
	}
	if (UAHDialogueSubsystem* Dialogue = InWorld.GetSubsystem<UAHDialogueSubsystem>())
	{
		Dialogue->OnLineChanged.AddUniqueDynamic(this, &UAHAudioSubsystem::HandleDialogueLine);
		Dialogue->OnSequenceComplete.AddUniqueDynamic(this, &UAHAudioSubsystem::HandleDialogueComplete);
	}
}

FName UAHAudioSubsystem::GetSemanticEventName(EAHAudioCue Cue) const
{
	switch (Cue)
	{
	case EAHAudioCue::Shot: return FName(TEXT("Weapon.M91.Fire"));
	case EAHAudioCue::Reload: return FName(TEXT("Weapon.M91.Reload"));
	case EAHAudioCue::Empty: return FName(TEXT("Weapon.M91.Empty"));
	case EAHAudioCue::Impact: return FName(TEXT("Weapon.M91.Impact"));
	case EAHAudioCue::Melee: return FName(TEXT("Combat.Melee"));
	case EAHAudioCue::Hurt: return FName(TEXT("Combat.Hurt"));
	case EAHAudioCue::Armor: return FName(TEXT("Combat.Armor"));
	case EAHAudioCue::Death: return FName(TEXT("Combat.Death"));
	case EAHAudioCue::Grenade: return FName(TEXT("Combat.Grenade"));
	case EAHAudioCue::Objective: return FName(TEXT("UI.Objective"));
	case EAHAudioCue::Dialogue: return FName(TEXT("UI.Dialogue"));
	case EAHAudioCue::Pickup: return FName(TEXT("UI.Pickup"));
	case EAHAudioCue::Footstep: return FName(TEXT("Player.Footstep"));
	case EAHAudioCue::FootstepRun: return FName(TEXT("Player.Footstep.Run"));
	case EAHAudioCue::Ambient: return FName(TEXT("Environment.Erebus"));
	default: return NAME_None;
	}
}

USoundBase* UAHAudioSubsystem::ResolveAuthoredCue(EAHAudioCue Cue)
{
	if (!AudioPalette)
	{
		return nullptr;
	}
	if (const TObjectPtr<USoundBase>* Known = ResolvedCues.Find(Cue))
	{
		return *Known;
	}
	USoundBase* Sound = nullptr;
	if (const TSoftObjectPtr<USoundBase>* Entry = AudioPalette->Events.Find(GetSemanticEventName(Cue)))
	{
		// The recorded library is licensed and kept out of the repository, so a build made from a
		// clean checkout does not have it. Those builds used to have a silent rifle.
		if (IsRealSound(Entry->ToSoftObjectPath()) && (Entry->Get() || FPackageName::DoesPackageExist(Entry->GetLongPackageName())))
		{
			Sound = Entry->LoadSynchronous();
		}
		if (!Sound)
		{
			if (const TCHAR* BuiltIn = GetBuiltInCuePath(Cue))
			{
				Sound = LoadObject<USoundBase>(nullptr, BuiltIn);
				UE_LOG(LogAshesOfHeaven, Display, TEXT("[Audio] %s uses the built-in sound %s"),
					*GetSemanticEventName(Cue).ToString(), *GetNameSafe(Sound));
			}
		}
	}
	ResolvedCues.Add(Cue, Sound);
	return Sound;
}

bool UAHAudioSubsystem::IsRealSound(const FSoftObjectPath& Path)
{
	const FString Package = Path.GetLongPackageName();
	return !Package.StartsWith(TEXT("/Game/Ashes/Audio/Weapons/M91/")) || Package.EndsWith(TEXT("/SC_M91_Fire"));
}

const TCHAR* UAHAudioSubsystem::GetBuiltInCuePath(EAHAudioCue Cue)
{
	switch (Cue)
	{
	case EAHAudioCue::Shot: return TEXT("/Game/Ashes/Audio/Cues/SC_M91_Fire.SC_M91_Fire");
	case EAHAudioCue::Reload: return TEXT("/Game/Ashes/Audio/Cues/SC_M91_Reload.SC_M91_Reload");
	case EAHAudioCue::Empty: return TEXT("/Game/Ashes/Audio/Cues/SC_M91_Empty.SC_M91_Empty");
	case EAHAudioCue::Impact: return TEXT("/Game/Ashes/Audio/Cues/SC_M91_Impact.SC_M91_Impact");
	case EAHAudioCue::Melee: return TEXT("/Game/Ashes/Audio/Cues/SC_Combat_Melee.SC_Combat_Melee");
	case EAHAudioCue::Grenade: return TEXT("/Game/Ashes/Audio/Cues/SC_Combat_Grenade.SC_Combat_Grenade");
	case EAHAudioCue::Pickup: return TEXT("/Game/Ashes/Audio/Cues/SC_UI_Pickup.SC_UI_Pickup");
	case EAHAudioCue::Footstep: return TEXT("/Game/Ashes/Audio/Cues/SC_SciFi_MetalStep.SC_SciFi_MetalStep");
	// There is no built-in running loop; single footsteps carry a sprint instead.
	default: return nullptr;
	}
}

USoundBase* UAHAudioSubsystem::ResolveAuthoredEnvironment(FName EnvironmentId)
{
	if (!AudioPalette)
	{
		return nullptr;
	}
	if (const TSoftObjectPtr<USoundBase>* Entry = AudioPalette->Environments.Find(EnvironmentId))
	{
		return Entry->LoadSynchronous();
	}
	return nullptr;
}

bool UAHAudioSubsystem::HasAuthoredCue(EAHAudioCue Cue) const
{
	return AudioPalette && AudioPalette->Events.Contains(GetSemanticEventName(Cue));
}

FName UAHAudioSubsystem::GetEnvironmentForStage(EAHChapterStage Stage)
{
	switch (Stage)
	{
	case EAHChapterStage::OpeningBlack:
	case EAHChapterStage::ChapterComplete: return NAME_None;
	case EAHChapterStage::TransitStation:
	case EAHChapterStage::VeilRevelation: return FName(TEXT("Environment.Transit"));
	case EAHChapterStage::ManticoreSection: return FName(TEXT("Environment.Manticore"));
	case EAHChapterStage::CathedralApproach:
	case EAHChapterStage::FailsafeOrder:
	case EAHChapterStage::CathedralInterior:
	case EAHChapterStage::SaelTransmission:
	case EAHChapterStage::FailsafeTerminal:
	case EAHChapterStage::Escape:
	case EAHChapterStage::OtherLucian:
	case EAHChapterStage::ErebusDestruction: return FName(TEXT("Environment.Cathedral"));
	case EAHChapterStage::TenYearsLater:
	case EAHChapterStage::MayaScene:
	case EAHChapterStage::NysaTransmission:
	case EAHChapterStage::FleetDeparture:
	case EAHChapterStage::StarsDisappearing: return FName(TEXT("Environment.PresentDay"));
	default: return FName(TEXT("Environment.Erebus"));
	}
}

void UAHAudioSubsystem::HandleChapterStageChanged(EAHChapterStage Stage)
{
	PlayEnvironment(GetEnvironmentForStage(Stage));
}

void UAHAudioSubsystem::PlayStageEnvironment()
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UAHChapterSubsystem* Chapter = GameInstance ? GameInstance->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	PlayEnvironment(Chapter ? GetEnvironmentForStage(Chapter->GetStage()) : NAME_None);
}

void UAHAudioSubsystem::PlayEnvironment(FName EnvironmentId)
{
	if (!GetWorld() || IsRunningCommandlet())
	{
		return;
	}
	if (EnvironmentId == ActiveEnvironmentId && IsValid(ActiveEnvironmentComponent) && ActiveEnvironmentComponent->IsPlaying())
	{
		return;
	}
	if (EnvironmentId.IsNone())
	{
		if (FadingEnvironmentComponent) FadingEnvironmentComponent->Stop();
		FadingEnvironmentComponent = ActiveEnvironmentComponent;
		if (FadingEnvironmentComponent) FadingEnvironmentComponent->FadeOut(1.5f, 0.0f);
		ActiveEnvironmentComponent = nullptr;
		ActiveEnvironmentId = NAME_None;
		return;
	}
	if (USoundBase* Environment = ResolveAuthoredEnvironment(EnvironmentId))
	{
		if (FadingEnvironmentComponent) FadingEnvironmentComponent->Stop();
		FadingEnvironmentComponent = ActiveEnvironmentComponent;
		if (ActiveEnvironmentComponent)
		{
			ActiveEnvironmentComponent->FadeOut(1.5f, 0.0f);
		}
		ActiveEnvironmentComponent = UGameplayStatics::SpawnSound2D(this, Environment, 1.0f, 1.0f, 0.0f, nullptr, false, true);
		ActiveEnvironmentId = EnvironmentId;
		if (ActiveEnvironmentComponent)
		{
			// While the opening story holds the dialogue back, its narrator speaks over the bed.
			const UAHDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UAHDialogueSubsystem>();
			const bool bStory = Dialogue && Dialogue->IsHeld();
			ActiveEnvironmentComponent->FadeIn(1.5f, bStory ? 0.24f : bDialogueActive ? 0.16f : 0.35f);
		}
		UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase4.4][Audio] Environment=%s Asset=%s"), *EnvironmentId.ToString(), *GetNameSafe(Environment));
	}
	else
	{
		UE_LOG(LogAshesOfHeaven, Error, TEXT("[Phase4.4][Audio] authored environment missing id=%s; no fallback is permitted"), *EnvironmentId.ToString());
	}
}

void UAHAudioSubsystem::HandleDialogueLine(FName Speaker, FText Subtitle, float Duration)
{
	bDialogueActive = true;
	if (ActiveEnvironmentComponent) ActiveEnvironmentComponent->AdjustVolume(0.18f, 0.16f);
}

void UAHAudioSubsystem::HandleDialogueComplete(FName SequenceId)
{
	// A completed one-shot may notify listeners while a different sequence is still
	// speaking. Reentrant listeners may also have started a replacement sequence.
	const UAHDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UAHDialogueSubsystem>() : nullptr;
	bDialogueActive = Dialogue && Dialogue->HasActiveDialogue();
	if (ActiveEnvironmentComponent)
	{
		ActiveEnvironmentComponent->AdjustVolume(bDialogueActive ? 0.18f : 0.75f, bDialogueActive ? 0.16f : 0.35f);
	}
}

void UAHAudioSubsystem::PlayWorldCue(EAHAudioCue Cue, const FVector& Location, float VolumeMultiplier, float PitchMultiplier)
{
	if (!bAudioPaletteReady || !GetWorld()) return;
	if (USoundBase* AuthoredCue = ResolveAuthoredCue(Cue))
	{
		UGameplayStatics::PlaySoundAtLocation(this, AuthoredCue, Location, VolumeMultiplier, PitchMultiplier);
		return;
	}
	UE_LOG(LogAshesOfHeaven, Error, TEXT("[Phase4.2][Audio] authored event missing=%s; playback skipped"),
		*GetSemanticEventName(Cue).ToString());
}

void UAHAudioSubsystem::PlayUICue(EAHAudioCue Cue, float VolumeMultiplier, float PitchMultiplier)
{
	if (!bAudioPaletteReady || !GetWorld()) return;
	if (USoundBase* AuthoredCue = ResolveAuthoredCue(Cue))
	{
		UGameplayStatics::PlaySound2D(this, AuthoredCue, VolumeMultiplier, PitchMultiplier);
		return;
	}
	UE_LOG(LogAshesOfHeaven, Error, TEXT("[Phase4.2][Audio] authored UI event missing=%s; playback skipped"),
		*GetSemanticEventName(Cue).ToString());
}
