#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

/** Colours of one suit of field armour. */
struct FAHSoldierArmorLook
{
	FLinearColor Plate = FLinearColor(0.085f, 0.095f, 0.075f);
	FLinearColor Trim = FLinearColor(0.030f, 0.032f, 0.035f);
	FLinearColor Visor = FLinearColor(0.75f, 0.32f, 0.06f);
	FLinearColor Cloth = FLinearColor(0.070f, 0.055f, 0.038f);
	FLinearColor Suit = FLinearColor(0.035f, 0.036f, 0.038f);
	bool bFieldPack = true;
	/** Off for the people whose face the story shows. */
	bool bHelmet = true;
	/** The body brings its own materials and keeps them. */
	bool bOwnBody = false;
};

/**
 * Field armour worn over a mannequin body. Scripts/art/ModelSoldierArmor.py makes the pieces in the
 * space of the bone each one rides, so they fit both mannequins and follow any animation.
 */
namespace AHSoldierArmor
{
	/** Everything Wear needs, for loading ahead of time. Empty when the pieces are not in this build. */
	ASHESOFHEAVEN_API TArray<FSoftObjectPath> GetAssetPaths();

	/** Dresses a body once. Returns the number of pieces it now wears. */
	ASHESOFHEAVEN_API int32 Wear(USkeletalMeshComponent& Body, const FAHSoldierArmorLook& Look = FAHSoldierArmorLook());
}
