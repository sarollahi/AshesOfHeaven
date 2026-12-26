#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Story/AHStoryPainter.h"

/**
 * What the drawn scenes are made of: colours, easing, ships and the planet. Shared
 * by the opening (AHStoryPainter) and by the scenes at the end of a level (AHEndScenePainter).
 */
// A name of its own: unity builds merge files, and words like Amber or Rise are not rare.
namespace AHStoryArt
{
	constexpr float StoryTau = 6.28318531f;
	inline const FLinearColor StoryBlack(0.0f, 0.0f, 0.0f, 1.0f);
	inline const FLinearColor StoryNone(0.0f, 0.0f, 0.0f, 0.0f);

	FLinearColor StoryTone(uint8 R, uint8 G, uint8 B, float Alpha = 1.0f);
	FLinearColor Faded(FLinearColor Color, float Alpha);
	FLinearColor Blend(const FLinearColor& A, const FLinearColor& B, float Alpha);
	inline FLinearColor Bone(float Alpha = 1.0f) { return StoryTone(0xE4, 0xDE, 0xCF, Alpha); }
	inline FLinearColor Amber(float Alpha = 1.0f) { return StoryTone(0xD9, 0x9A, 0x50, Alpha); }
	inline FLinearColor Steel(float Alpha = 1.0f) { return StoryTone(0x9F, 0xB4, 0xBA, Alpha); }
	inline FLinearColor Signal(float Alpha = 1.0f) { return StoryTone(0x86, 0xC2, 0xD4, Alpha); }
	inline FLinearColor Alarm(float Alpha = 1.0f) { return StoryTone(0xD8, 0x4A, 0x38, Alpha); }

	/** 0 before From, 1 after To, eased. */
	float Rise(float From, float To, float Value);
	/** The same number between 0 and 1 for the same seed, every frame. */
	float Chance(int32 Seed);
	float SmoothNoise(const FVector3f& P);
	float Rugged(const FVector3f& P);

	void PaintStars(FAHStoryFrame& Frame, float Time, int32 Count, float Bottom, float Drift);
	/** A warship from the side, bow to the left. Length in slate units. */
	void PaintShip(FAHStoryFrame& Frame, const FVector2f& At, float Length, const FLinearColor& Hull, const FLinearColor& Edge, float Burn, float Alpha);
	/**
	 * Erebus from orbit, with its colony and the fleet. Burnt is how far the failsafe has run around
	 * the planet, in radians; 0 leaves it whole.
	 */
	void PaintColony(FAHStoryFrame& Frame, float Local, float Burnt = 0.0f);

	/** Eyes that close over the picture: 0 is open, 1 is shut. */
	void PaintLids(FAHStoryFrame& Frame, float Shut);
}
