#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Story/AHStoryPainter.h"

/**
 * What the drawn scenes are made of: colours, easing, the planet and rendered pictures. Shared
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

	/**
	 * How a rendered picture, 16 by 9, lies on the frame. It covers a frame of any shape. Middle is the
	 * place of the picture that comes to the middle of the frame, as far as its edges allow.
	 */
	struct FStoryPan
	{
		FVector2f Corner;
		FVector2f Extent;

		FStoryPan(const FVector2f& Frame, FVector2f Middle, float Zoom);
		FVector2f At(const FVector2f& Place) const { return Corner + Place * Extent; }
	};

	/** The net of points on which a picture lies when it does not show everywhere. */
	constexpr int32 StoryNetColumns = 96;
	constexpr int32 StoryNetRows = 54;
	constexpr int32 StoryNetPoints = (StoryNetColumns + 1) * (StoryNetRows + 1);
	FVector2f GetNetPlace(int32 Point);

	void PaintImage(FAHStoryFrame& Frame, EAHStoryImage Image, const FStoryPan& Pan, const FLinearColor& Color = FLinearColor::White);
	/** One colour for each point of the net. White shows the picture as it is, and alpha how much of it. */
	void PaintNet(FAHStoryFrame& Frame, EAHStoryImage Image, const FStoryPan& Pan, TConstArrayView<FLinearColor> Colors);

	/**
	 * Erebus from orbit, with its colony and the fleet. Burnt is how far the failsafe has run around
	 * the planet, in radians; 0 leaves it whole.
	 */
	void PaintColony(FAHStoryFrame& Frame, float Local, float Burnt = 0.0f);
	/** Over the same picture: waves that leave the Cathedral, over the ground and then into space. */
	void PaintColonySignal(FAHStoryFrame& Frame, float Local, float Since);

	/** Eyes that close over the picture: 0 is open, 1 is shut. */
	void PaintLids(FAHStoryFrame& Frame, float Shut);
}
