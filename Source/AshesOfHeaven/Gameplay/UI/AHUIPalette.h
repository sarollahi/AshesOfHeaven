#pragma once

#include "CoreMinimal.h"

/**
 * The palette printed on the HUD target (References/HUDTargets/Phase4_2_HUD_Target_Draft.svg).
 * The menu and the HUD each used to carry their own copy and neither matched it: the menu's bone
 * had a mistyped blue channel and read as mustard, and the HUD ran brighter than the target.
 */
namespace AHUIPalette
{
	inline const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(0x0D, 0x11, 0x14));
	inline const FLinearColor Bone = FLinearColor::FromSRGBColor(FColor(0xD8, 0xD1, 0xBF));
	inline const FLinearColor Amber = FLinearColor::FromSRGBColor(FColor(0xC2, 0x8A, 0x4B));
	inline const FLinearColor Cool = FLinearColor::FromSRGBColor(FColor(0x8F, 0xA1, 0xA3));
	inline const FLinearColor Alert = FLinearColor::FromSRGBColor(FColor(0xB4, 0x5F, 0x52));

	inline FLinearColor WithAlpha(const FLinearColor& Color, float Alpha)
	{
		return FLinearColor(Color.R, Color.G, Color.B, Alpha);
	}
}
