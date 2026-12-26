#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/SoftObjectPath.h"
#include "AHAudioSubsystem.generated.h"

class UAHAudioPaletteData;
class USoundBase;
class UAudioComponent;
enum class EAHChapterStage : uint8;

UENUM()
enum class EAHAudioCue : uint8
{
	Shot,
	Reload,
	Empty,
	Impact,
	Melee,
	Hurt,
	Armor,
	Death,
	Grenade,
	Objective,
	Dialogue,
	Pickup,
	Footstep,
	/** The sprint layer: a continuous running-feet loop the player carries while
	 *  sprinting, replacing the per-step one-shots that would stack at sprint cadence. */
	FootstepRun,
	Ambient
};

/**
 * Runtime audio palette used until authored sound design assets replace the greybox cues.
 * Keeping the palette in the game module means packaged builds never silently lose feedback
 * when a Blueprint sound property has not been assigned.
 */
UCLASS()
class ASHESOFHEAVEN_API UAHAudioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	void PlayWorldCue(EAHAudioCue Cue, const FVector& Location, float VolumeMultiplier = 1.0f, float PitchMultiplier = 1.0f);
	void PlayUICue(EAHAudioCue Cue, float VolumeMultiplier = 1.0f, float PitchMultiplier = 1.0f);

	bool IsAudioPaletteReady() const { return bAudioPaletteReady; }
	bool HasAuthoredCue(EAHAudioCue Cue) const;
	/** NAME_None deliberately leaves the cold open and completed chapter in silence. */
	static FName GetEnvironmentForStage(EAHChapterStage Stage);

	/** The sound bed under a picture that is not part of a stage; NAME_None fades to silence. */
	void PlayEnvironment(FName EnvironmentId);
	/** Back to the bed of the stage the chapter is in. */
	void PlayStageEnvironment();

	/** The authored sound itself, for callers that manage their own component - a loop
	 *  cannot go through PlayWorldCue, which is fire-and-forget. */
	USoundBase* GetAuthoredCueSound(EAHAudioCue Cue) { return ResolveAuthoredCue(Cue); }

	/**
	 * False for the first reload, empty and impact sounds of the M91: these three assets are copies of
	 * its shot, so an empty rifle fired and every hit of an enemy was a second gunshot.
	 */
	static bool IsRealSound(const FSoftObjectPath& Path);

private:
	FName GetSemanticEventName(EAHAudioCue Cue) const;
	USoundBase* ResolveAuthoredCue(EAHAudioCue Cue);
	/** The project's own sound for an event whose recording is not part of this copy of the game. */
	static const TCHAR* GetBuiltInCuePath(EAHAudioCue Cue);
	USoundBase* ResolveAuthoredEnvironment(FName EnvironmentId);
	UFUNCTION()
	void HandleChapterStageChanged(EAHChapterStage Stage);
	UFUNCTION()
	void HandleDialogueLine(FName Speaker, FText Subtitle, float Duration);
	UFUNCTION()
	void HandleDialogueComplete(FName SequenceId);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveEnvironmentComponent;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> FadingEnvironmentComponent;
	FName ActiveEnvironmentId;
	bool bDialogueActive = false;

	UPROPERTY(Transient)
	TObjectPtr<UAHAudioPaletteData> AudioPalette;

	/** Looked up once each: a missing file would otherwise be searched for on every shot. */
	UPROPERTY(Transient)
	TMap<EAHAudioCue, TObjectPtr<USoundBase>> ResolvedCues;

	bool bAudioPaletteReady = false;
};
