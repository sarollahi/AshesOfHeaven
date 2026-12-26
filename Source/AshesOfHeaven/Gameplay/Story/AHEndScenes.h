#pragma once

#include "CoreMinimal.h"

/**
 * What closes a level, and the two pictures the chapter itself can end with. The six levels end with
 * a scene filmed in the level (AHStoryShots); the planet seen from orbit is drawn.
 */
enum class EAHEndPicture : uint8
{
	/** Level 1: the line stands and the survivors walk out behind it. */
	Line,
	/** Level 2: the face of the survivor on Platform 02. */
	Survivor,
	/** Level 3: the Manticore on its way to the Cathedral. */
	Manticore,
	/** Level 4: the doors of the Cathedral open. */
	Doors,
	/** Level 5: the failsafe is armed around the planet and the countdown stops. */
	Failsafe,
	/** Level 6: Lucian and Maya in the shelter, the Cathedral coming down behind them. */
	Shelter,
	/** Under the last dialogue: Erebus burns, seen from orbit. */
	LastLight,
	/** The countdown ran out: the signal leaves the planet. */
	Transmission,
	/** The player died. Lies over the level, which a falling camera films. */
	Fallen
};

struct FAHEndScene
{
	EAHEndPicture Picture;
	/** What has been achieved, in one sentence. */
	const TCHAR* Line;
	float Length;
	/** When something in the picture is loud, in seconds; 0 when nothing is. */
	float LoudAt;
};

/**
 * The short scene at the end of each level that shows its goal being reached, and the one when the
 * player dies. The words repeat what the level's goal, the briefing or the dialogue already said.
 */
namespace AHEndScenes
{
	/** One for each of AHCampaignLevels::GetLevels(), in the same order. */
	TConstArrayView<FAHEndScene> GetLevelScenes();
	/** The scene of AHStoryShots that is filmed for it, or empty where nothing is. */
	const TCHAR* GetShot(EAHEndPicture Picture);
	/** What stays undone when the player dies in this level. */
	const TCHAR* GetFallenLine(int32 Level);

	/** The two pictures that lie behind the subtitles or the headline instead of taking the screen. */
	inline bool IsBackdrop(EAHEndPicture Picture) { return Picture == EAHEndPicture::LastLight || Picture == EAHEndPicture::Transmission; }

	/** The game fades out before a scene, counted in negative time, and in again after it. */
	constexpr float LeadSeconds = 0.45f;
	constexpr float LeaveSeconds = 0.55f;
	/** The last enemy is seen to fall and the last step is taken before the level ends. */
	constexpr float WaitSeconds = 0.8f;
	/** Somebody has to have played in a level before its end is worth a scene; a loaded save has not. */
	constexpr float PlayedSeconds = 2.0f;

	constexpr float FallenSeconds = 5.2f;
	/** Nobody has to watch it twice: a key ends it from here on. */
	constexpr float DeafSeconds = 0.45f;

	/**
	 * The fall of someone who has been hit: from standing height to the ground and over on one side.
	 * Side is 1 to fall to the right, -1 to the left; Drop is how far the ground is below the eye.
	 */
	void GetFall(float Local, float Side, float Drop, FVector& OutOffset, FRotator& OutTurn);
}
