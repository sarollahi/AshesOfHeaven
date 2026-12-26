#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;
class UWorld;

/**
 * Makes the scenery the player sees the scenery the player collides with.
 *
 * The chapter used to run on two unrelated layers: visible art with collision switched off, and a
 * set of invisible blocks that only roughly followed it. Walls could be walked through, and open
 * ground had blocks nobody could see. The visible layer is now the solid one.
 *
 * That art was placed while nothing in it could block anybody, so some of it stands across the
 * route. RouteFixes moves or removes those pieces, and Dressing gives the battlefield visible cover
 * where it only had invisible blocks. All positions are world space.
 */
namespace AHSceneryCollision
{
	/** A piece found by mesh and position, then moved by Offset or taken out. */
	struct FRouteFix
	{
		const TCHAR* Mesh;
		FVector Origin;
		FVector Offset;
		bool bRemove;
	};

	/** Pieces found by mesh and area that a modelled hall replaces. Only applied where that hall is installed. */
	struct FHallFix
	{
		const TCHAR* Hall;
		const TCHAR* Mesh;
		FVector Min;
		FVector Max;
		FVector Offset;
		bool bRemove;
	};

	/** A kit piece the director adds. */
	struct FKitPiece
	{
		const TCHAR* Mesh;
		FVector Location;
		FRotator Rotation;
		FVector Scale;
	};

	ASHESOFHEAVEN_API TConstArrayView<FRouteFix> GetRouteFixes();
	ASHESOFHEAVEN_API TConstArrayView<FHallFix> GetHallFixes();
	ASHESOFHEAVEN_API TConstArrayView<FKitPiece> GetDressing();

	/** The walking line through the ground and Cathedral sections, on the floor. */
	ASHESOFHEAVEN_API TConstArrayView<FVector> GetRoute();

	/** Cloth, cables, puddles and loose grit: visible, but nothing a body should catch on. */
	ASHESOFHEAVEN_API bool IsWalkThrough(const FString& MeshName);

	ASHESOFHEAVEN_API bool MakeSolid(UStaticMeshComponent* Component);

	struct FResult
	{
		int32 Solid = 0;
		int32 Moved = 0;
		int32 Removed = 0;
	};

	/** Applies the route fixes and makes every presentation piece near the play space solid. */
	ASHESOFHEAVEN_API FResult Apply(UWorld* World);

	/** Presentation pieces a walking body cannot get past on the route line. */
	ASHESOFHEAVEN_API void FindRouteObstructions(UWorld* World, TArray<UStaticMeshComponent*>& OutComponents);
}
