#pragma once

#include "CoreMinimal.h"

class UDecalComponent;
class UWorld;

/**
 * The soot, oil and dirt decals of the authored levels.
 *
 * Their materials have one opacity over the whole decal and a red dark tone, so the street lay under
 * overlapping see-through boxes: pale, matt and blotched with red. They get a material that fades out
 * inside the box. Without that material they are hidden, which looks better than the boxes.
 */
namespace AHSceneryStains
{
	struct FResult
	{
		int32 Softened = 0;
		int32 Hidden = 0;
	};

	/** True for a decal that still draws as a box. */
	ASHESOFHEAVEN_API bool IsHardEdged(const UDecalComponent* Decal);

	ASHESOFHEAVEN_API FResult Apply(UWorld* World);
}
