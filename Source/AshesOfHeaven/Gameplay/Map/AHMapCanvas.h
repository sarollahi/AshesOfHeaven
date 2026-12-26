#pragma once

#include "CoreMinimal.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"

struct FSlateBrush;

/** How the world lies on the screen: which point is where, how big, and which way is up. */
struct FAHMapView
{
	FVector2D Centre = FVector2D::ZeroVector;
	FVector2f Origin = FVector2f::ZeroVector;
	/** Slate units per centimetre. */
	float Scale = 0.1f;
	/** World yaw that points up on screen. -90 puts north, which is -Y, at the top. */
	float UpYaw = -90.0f;

	FVector2f ToScreen(const FVector2D& World) const;
	FVector2f ToScreen(const FVector& World) const { return ToScreen(FVector2D(World.X, World.Y)); }
	FVector2D ToWorld(const FVector2f& Screen) const;
	/** Screen direction of a world yaw. */
	FVector2f Direction(float Yaw) const;
};

/**
 * The few shapes the map and the compass are drawn from. Every filled shape carries a one-unit
 * soft edge of its own, because Slate does not smooth custom geometry.
 */
class FAHMapCanvas
{
public:
	FAHMapCanvas(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, float InOpacity, const FSlateBrush& InFill);

	/** Convex outline, in either direction. */
	void Fill(TConstArrayView<FVector2f> Outline, const FLinearColor& Color, float Feather = 1.0f);
	/** Convex outline with a colour per corner and hard edges. */
	void Shade(TConstArrayView<FVector2f> Outline, TConstArrayView<FLinearColor> Colors);
	/** The part of the level picture that lies inside a convex outline. */
	void Picture(const FSlateBrush& Map, const FVector2D& MapMin, const FVector2D& MapSize, const FAHMapView& View,
		TConstArrayView<FVector2f> Outline, const FLinearColor& Tint);

	void Box(const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color, float Feather = 0.5f);
	void Frame(const FVector2f& Min, const FVector2f& Max, float Thickness, const FLinearColor& Color);
	void Line(const FVector2f& From, const FVector2f& To, float Thickness, const FLinearColor& Color);
	void Dashes(const FVector2f& From, const FVector2f& To, float Thickness, float Dash, float Gap, float Phase, const FLinearColor& Color);
	void Disc(const FVector2f& Centre, float Radius, const FLinearColor& Color);
	void Ring(const FVector2f& Centre, float Radius, float Thickness, const FLinearColor& Color);
	/** The mission marker: a filled diamond in a dark rim. */
	void Diamond(const FVector2f& Centre, float Radius, const FLinearColor& Color);
	/** Where a level ends: a pennant on a pole that stands on the place. */
	void Flag(const FVector2f& Foot, float Height, const FLinearColor& Color);
	/** A person: an arrowhead with a notched tail, in a dark rim. */
	void Arrow(const FVector2f& Centre, const FVector2f& Direction, float Radius, const FLinearColor& Color);

	/** Align is 0 for left or top of the text at Position, 0.5 for its middle, 1 for right or bottom. */
	void Text(const FString& Value, const FVector2f& Position, float Size, const FLinearColor& Color, const FVector2f& Align, bool bBold = true);
	static FVector2f Measure(const FString& Value, float Size, bool bBold = true);

	int32 GetLayer() const { return Layer; }

private:
	FColor Pack(const FLinearColor& Color) const;
	void Submit(const FSlateBrush& Brush, TArray<FSlateVertex>&& Vertices, TArray<SlateIndex>&& Indices);
	void Head(const FVector2f& Centre, const FVector2f& Direction, float Radius, const FLinearColor& Color);

	const FGeometry& Geometry;
	FSlateWindowElementList& Elements;
	int32 Layer;
	float Opacity;
	const FSlateBrush& FillBrush;
};
