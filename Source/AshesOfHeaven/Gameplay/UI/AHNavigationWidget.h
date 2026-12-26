#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AHNavigationWidget.generated.h"

class FAHMapCanvas;
class UAHTacticalMapSubsystem;

/** The navigation layer over the field: heading strip, minimap, and the marker on the objective. */
UCLASS()
class ASHESOFHEAVEN_API UAHNavigationWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Compass heading of a world yaw. The map has north at -Y, so +X is east. */
	static float HeadingFromYaw(float Yaw) { return FRotator::ClampAxis(Yaw + 90.0f); }

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void PaintCompass(FAHMapCanvas& Canvas, const FVector2f& Screen) const;
	void PaintMinimap(FAHMapCanvas& Canvas, const FVector2f& Screen, const UAHTacticalMapSubsystem& Map) const;
	void PaintWaypoint(FAHMapCanvas& Canvas, const FVector2f& Screen) const;

	FVector PawnLocation = FVector::ZeroVector;
	float PawnYaw = 0.0f;
	float ViewYaw = 0.0f;
	float FieldOfView = 90.0f;
	FVector Objective = FVector::ZeroVector;
	bool bHasObjective = false;
	/** The current objective is the one that finishes the level. */
	bool bObjectiveEndsLevel = false;
	FVector LevelEnd = FVector::ZeroVector;
	bool bTouchLayout = false;
	/** Half the width of the minimap, in cm. Wider when driving. */
	float Reach = 3600.0f;
	float Presence = 0.0f;
};
