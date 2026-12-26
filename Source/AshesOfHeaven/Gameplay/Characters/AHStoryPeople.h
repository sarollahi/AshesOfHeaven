#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AHStoryPeople.generated.h"

class ASkeletalMeshActor;
struct FAHSoldierArmorLook;
class UAnimSequence;
class USkeletalMeshComponent;

/** The people of the chapter who have a face of their own. Made by Scripts/people and Scripts/AuthorPeople.py. */
enum class EAHStoryPerson : uint8
{
	Lucian,
	Maya,
	Sael,
	Ivo,
	/** The old woman on Platform 02. */
	Survivor,
	WalkerMan,
	WalkerWoman
};

/** What a face does, each from 0 to 1; the eyes also look to -1. The names are those of the mesh. */
struct FAHFace
{
	float Blink = 0.0f;
	float Wide = 0.0f;
	float BrowsDown = 0.0f;
	float BrowsWorry = 0.0f;
	float JawOpen = 0.0f;
	float Smile = 0.0f;
	float Frown = 0.0f;
	float Press = 0.0f;
	float Round = 0.0f;
	float LookSide = 0.0f;
	float LookUp = 0.0f;
};

namespace AHStoryPeople
{
	const TCHAR* GetName(EAHStoryPerson Person);
	/** Everybody who is in this build, for loading ahead of time. */
	ASHESOFHEAVEN_API TArray<FSoftObjectPath> GetAssetPaths();

	/**
	 * Turns a mannequin body into this person, in the game's armour but without its helmet where
	 * the person is a soldier. Returns false when the person is not in this build. Worn replaces the
	 * colours of the armour.
	 */
	ASHESOFHEAVEN_API bool Become(USkeletalMeshComponent& Body, EAHStoryPerson Person, const FAHSoldierArmorLook* Worn = nullptr);
	/** Somebody who stands in the world to be looked at. Yaw is where the face points to. */
	ASHESOFHEAVEN_API ASkeletalMeshActor* Spawn(UWorld& World, EAHStoryPerson Person, const FVector& Feet, float Yaw, const TCHAR* Animation, float AnimationAt = 0.0f);

	/** Blinks and small glances: a face that waits. */
	ASHESOFHEAVEN_API FAHFace GetWaiting(float Time, int32 Seed);
	/** The mouth of somebody who speaks, on top of what the face already does. */
	ASHESOFHEAVEN_API void Speak(FAHFace& Face, float Time, float Strength);
	void Show(USkeletalMeshComponent& Body, const FAHFace& Face);
}

/** Keeps the face of a story person alive, also while the game is paused for a scene. */
UCLASS()
class ASHESOFHEAVEN_API UAHFaceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAHFaceComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Held on top of the blinking. */
	FAHFace Mood;
	/** The mouth moves while the dialogue gives this speaker a line. */
	FName Speaker = NAME_None;
	int32 Seed = 0;

private:
	float Time = 0.0f;
	float Speaking = 0.0f;
};
