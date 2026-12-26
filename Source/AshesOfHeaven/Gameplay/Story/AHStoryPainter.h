#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Story/AHOpeningStory.h"

struct FAHStoryVertex
{
	FVector2f At;
	FLinearColor Color;
};

struct FAHStoryText
{
	FString Value;
	FVector2f At;
	float Size = 20.0f;
	/** Lines are broken at this width; 0 keeps the text on one line. */
	float Width = 0.0f;
	/** 0 puts the left edge at the position, 1 the right edge. */
	float Align = 0.0f;
	FLinearColor Color;
	bool bBold = false;
};

/** One picture of the opening: coloured triangles in the order they cover each other, then text. */
struct FAHStoryFrame
{
	FVector2f Size = FVector2f(1920.0f, 1080.0f);
	TArray<FAHStoryVertex> Vertices;
	TArray<uint32> Indices;
	TArray<FAHStoryText> Texts;

	void Quad(const FVector2f& A, const FVector2f& B, const FVector2f& C, const FVector2f& D,
		const FLinearColor& ColorA, const FLinearColor& ColorB, const FLinearColor& ColorC, const FLinearColor& ColorD);
	void Quad(const FVector2f& A, const FVector2f& B, const FVector2f& C, const FVector2f& D, const FLinearColor& Color);
	void Box(const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color);
	/** One colour above, another below. */
	void Fade(const FVector2f& Min, const FVector2f& Max, const FLinearColor& Top, const FLinearColor& Bottom);
	/** Soft on both sides, because nothing smooths these triangles. */
	void Line(const FVector2f& From, const FVector2f& To, float Thickness, const FLinearColor& FromColor, const FLinearColor& ToColor);
	void Line(const FVector2f& From, const FVector2f& To, float Thickness, const FLinearColor& Color) { Line(From, To, Thickness, Color, Color); }
	void Glow(const FVector2f& Centre, float Radius, const FLinearColor& Color, float Flat = 1.0f);
	void Text(const FString& Value, const FVector2f& At, float FontSize, const FLinearColor& Color, float Width = 0.0f, float Align = 0.0f, bool bBold = false);
};

namespace AHStoryPainter
{
	/**
	 * Draws one moment of the opening. Filmed scenes leave the middle of the picture open for the
	 * level behind it. SkipHint and NextHint are the keys as the player has them.
	 */
	void Paint(FAHStoryFrame& Frame, int32 Scene, float Local, const FString& NextHint, const FString& SkipHint);

	/** Whether a click or a finger is on the corner with the skip hint; anywhere else means next. */
	bool IsOnSkip(const FVector2f& ScreenSize, const FVector2f& At);
}
