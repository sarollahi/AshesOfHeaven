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
	/** Degrees the picture is tilted. */
	float RollFrom = 0.0f;
	float RollTo = 0.0f;
	/** Sets off and stops gently instead of moving evenly. */
	bool bEase = false;
};

/** What a scene changes about the light of the level. Without this line the level stays as it is. */
struct FAHShotGrade
{
	bool bSet = false;
	/** A fixed brightness the eye is used to; lower is brighter. 0 lets it adapt as in the game. */
	float Exposure = 0.0f;
	/** How much is left of the sun and the sky, and of the lamps and fires of the level. */
	float Sky = 1.0f;
	float Lamps = 1.0f;
	/** Times the haze. */
	float Fog = 1.0f;
	float Bloom = -1.0f;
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
	/** With a cone it is a lamp that points from At to Look, and to LookTo in the end. Degrees from the middle to the edge. */
	float Cone = 0.0f;
	float Inner = -1.0f;
	FVector Look = FVector::ZeroVector;
	FVector LookTo = FVector::ZeroVector;
	/** How much of the beam is seen in the haze. */
	float Air = 0.15f;
	/** Who carries it. All places are then measured from their feet. */
	int32 On = INDEX_NONE;
};

enum class EAHShotRole : uint8
{
	/** Somebody with a face. */
	Person,
	/** A soldier with the helmet on. */
	Guard,
	/** One of the enemies. */
	Creature,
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
	/** For a prop: its mesh, below /Game/Ashes. For a creature: its name. */
	FString Mesh;
	/** One of the names in AHStoryShots::GetAnimation. */
	FString Animation = TEXT("Idle");
	/** Seconds into the animation when the scene opens. */
	float Phase = 0.0f;
	/** Centimetres a second along Yaw; negative for as fast as the animation walks. */
	float Speed = -1.0f;
	float Scale = 1.0f;
	/** When it starts to move; until then it holds the pose of Phase. */
	float Start = -1.0f;
	/** Times the speed of the animation. */
	float Tempo = 1.0f;
	/** Plays the animation only once and holds the end. */
	bool bOnce = false;
	/** How high above the ground. */
	float Lift = 0.0f;
	/** How a creature is turned, to climb walls and ceilings. */
	float Pitch = 0.0f;
	float Roll = 0.0f;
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
	FAHShotGrade Grade;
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
