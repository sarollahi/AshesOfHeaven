#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Characters/AHStoryPeople.h"

/** How a scene is seen. With Follow, the places are offsets from whoever is followed. */
struct FAHShotCamera
{
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	FVector LookFrom = FVector::ZeroVector;
	FVector LookTo = FVector::ZeroVector;
	int32 Follow = INDEX_NONE;
	/** The camera travels along instead of only turning after them. */
	bool bRide = false;
	/** Field of view in degrees. */
	float LensFrom = 40.0f;
	float LensTo = 40.0f;
	/** F-stop; 0 keeps everything sharp. Focus is the distance, 0 for whatever is looked at. */
	float Stop = 0.0f;
	float Focus = 0.0f;
	/** Exposure bias in stops. */
	float Bias = 0.0f;
	/** How unsteady the hand is that holds it. */
	float Hand = 1.0f;
};

struct FAHShotLight
{
	FVector At = FVector::ZeroVector;
	/** Moves there over the scene. */
	FVector To = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	float Candela = 60.0f;
	float Radius = 700.0f;
	float Source = 14.0f;
	/** Comes on at From within Rise seconds, and goes out at Until within Fall seconds. */
	float From = -1.0f;
	float Rise = 0.05f;
	float Until = 1000.0f;
	float Fall = 0.05f;
	/** 0 is steady, 1 is a fire. */
	float Flicker = 0.0f;
	bool bShadow = true;
};

enum class EAHShotRole : uint8
{
	/** Somebody with a face. */
	Person,
	/** A soldier with the helmet on. */
	Guard,
	Vehicle,
	/** A thing that stands there. */
	Prop
};

struct FAHShotActor
{
	EAHShotRole Role = EAHShotRole::Person;
	EAHStoryPerson Person = EAHStoryPerson::Lucian;
	/** The feet; the height is only a hint, the ground is looked for. */
	FVector At = FVector::ZeroVector;
	float Yaw = 0.0f;
	/** For a prop: its mesh, below /Game/Ashes. */
	FString Mesh;
	/** One of the names in AHStoryShots::GetAnimation. */
	FString Animation = TEXT("Idle");
	/** Seconds into the animation when the scene opens. */
	float Phase = 0.0f;
	/** Centimetres a second along Yaw; negative for as fast as the animation walks. */
	float Speed = -1.0f;
	float Scale = 1.0f;
	bool bRifle = false;
	FAHFace Mood;
	float Glow = 0.0f;
};

/** A face that changes during the scene. */
struct FAHShotMood
{
	int32 Actor = 0;
	float At = 0.0f;
	float Over = 0.5f;
	FAHFace Mood;
	float Glow = 0.0f;
};

/** Smoke, fire or dust from /Game/Ashes/VFX. */
struct FAHShotEffect
{
	FString Name;
	FVector At = FVector::ZeroVector;
	float Scale = 1.0f;
	float Start = 0.0f;
	/** Seconds it has already been going on when it is first seen. */
	float Warm = 0.0f;
};

struct FAHShotJolt
{
	float At = 0.0f;
	/** Degrees. */
	float Strength = 1.0f;
};

struct FAHShot
{
	FString Name;
	FAHShotCamera Camera;
	TArray<FAHShotLight> Lights;
	TArray<FAHShotActor> Actors;
	TArray<FAHShotMood> Moods;
	TArray<FAHShotEffect> Effects;
	TArray<FAHShotJolt> Jolts;

	/** Where the camera is and looks, with whoever is followed at Followed. */
	ASHESOFHEAVEN_API void GetView(float Time, float Length, const FVector& Followed, FVector& OutLocation, FRotator& OutRotation, float& OutLens, float& OutFocus) const;
	ASHESOFHEAVEN_API void GetMood(int32 Actor, float Time, FAHFace& OutMood, float& OutGlow) const;
	/** 0 to 1. */
	ASHESOFHEAVEN_API static float GetLevel(const FAHShotLight& Light, float Time, int32 Seed);
};

/**
 * The scenes that are filmed in the level itself: who stands where, how it is lit and what the
 * camera does. They are written as text, one thing a line, in AHStoryShotScript.inl. A finished game
 * takes a changed copy of that file with -StageFile=<file>, to try a scene without building again.
 */
namespace AHStoryShots
{
	/** Reads scenes from text. Everything it does not understand is added to OutProblems. */
	ASHESOFHEAVEN_API TArray<FAHShot> Read(const FString& Text, TArray<FString>& OutProblems);
	/** The scenes of this build. */
	ASHESOFHEAVEN_API const TArray<FAHShot>& GetAll();
	ASHESOFHEAVEN_API const FAHShot* Find(const FString& Name);
	/** Path of an animation, or empty when the name is unknown. */
	ASHESOFHEAVEN_API FString GetAnimation(const FString& Name);
	/** Everything the scenes need, for loading ahead of time. */
	ASHESOFHEAVEN_API TArray<FSoftObjectPath> GetAssetPaths();
}
