#pragma once

#include "CoreMinimal.h"

/** What a scene of the opening shows. The last three are filmed in the level, the others are drawn. */
enum class EAHStoryPicture : uint8
{
	Colony,
	Network,
	Lucian,
	Maya,
	Sael,
	Ivo,
	Street,
	Station,
	Fall
};

struct FAHStoryScene
{
	EAHStoryPicture Picture;
	const TCHAR* Heading;
	const TCHAR* First;
	const TCHAR* Second;
	/** Seconds into the scene. */
	float SecondAt;
	float Length;
	/** An entry of the audio palette, or empty for silence. */
	const TCHAR* Ambience;
};

/**
 * The story a new game opens with: what Erebus was, what is happening to it and who the squad is.
 * It ends where the cold open begins. Everything it says is already said by the mission briefing or
 * the character notes; what the Veil does to people and what the Cathedral is stay out of it.
 */
namespace AHOpeningStory
{
	TConstArrayView<FAHStoryScene> GetScenes();
	float GetLength();
	float GetSceneStart(int32 Scene);
	/** False once the story is over. */
	bool FindScene(float Time, int32& OutScene, float& OutLocal);

	inline bool IsFilmed(EAHStoryPicture Picture) { return Picture >= EAHStoryPicture::Street; }
	/** Where the camera stands in a filmed scene. */
	void GetCamera(EAHStoryPicture Picture, float Local, float Length, FVector& OutLocation, FRotator& OutRotation);
}
