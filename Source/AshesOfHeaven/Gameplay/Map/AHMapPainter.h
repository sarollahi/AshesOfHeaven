#pragma once

#include "CoreMinimal.h"

/** What the topmost surface of a map cell belongs to. */
enum class EAHMapKind : uint8
{
	Nothing,
	Ground,
	Road,
	Structure,
	Cover,
	Wreck,
	Rubble
};

/** The level seen from straight above, one entry per cell. X runs along the rows. */
struct FAHMapSurvey
{
	FVector2D Min = FVector2D::ZeroVector;
	float CellSize = 20.0f;
	int32 Width = 0;
	int32 Height = 0;
	/** Topmost surface above the walkable floor under it, in cm. */
	TArray<float> Relief;
	TArray<EAHMapKind> Kind;
	/** 1 where a standing body does not fit. */
	TArray<uint8> Blocked;
	/** 1 where the player can walk to. */
	TArray<uint8> Reach;

	int32 Index(int32 X, int32 Y) const { return Y * Width + X; }
	void Allocate(const FVector2D& InMin, const FVector2D& InMax, float InCellSize);
	/** Fills Reach outward from the given points through everything that is not blocked. */
	void FloodReach(const TArray<FVector2D>& Seeds);
};

/**
 * Turns a survey into the picture on the minimap and the field map: relief lit from the north
 * west, cast shadows, bevelled buildings, and ground the player cannot reach pushed back.
 * Plain data in, plain pixels out, so it runs on a worker thread.
 */
namespace AHMapPainter
{
	/** Scale is output pixels per cell. Pixels are sRGB, row by row, X to the right and Y down. */
	void Paint(const FAHMapSurvey& Survey, int32 Scale, TArray<FColor>& OutPixels);
}
