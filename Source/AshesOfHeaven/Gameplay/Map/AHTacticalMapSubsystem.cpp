#include "Gameplay/Map/AHTacticalMapSubsystem.h"

#include "AshesOfHeaven.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Chapter/AHChapterTypes.h"
#include "Gameplay/Combat/AHCombatantCharacter.h"
#include "Gameplay/Combat/AHGameplayTypes.h"
#include "Gameplay/Combat/AHHealthComponent.h"
#include "Gameplay/Level/AHHallShell.h"
#include "Gameplay/Level/AHSceneryCollision.h"
#include "Gameplay/Vehicles/AHManticoreVehicle.h"
#include "Misc/App.h"
#include "TextureResource.h"

namespace
{
	const FVector2D SurveyMin(-2600.0, -4200.0);
	const FVector2D SurveyMax(26000.0, 4200.0);
	constexpr float SurveyCell = 20.0f;
	/** The level is closed at Y=+-1990, so nobody stands further out than this. */
	constexpr float WalkableHalfWidth = 2010.0f;
	/** Above a standing body, and the height from which AHMapPainter calls something a roof. */
	constexpr float HeadRoom = 190.0f;
	constexpr double ContactMemory = 4.0;
	constexpr float MapSpotRange = 8000.0f;

	/** Floor height along the mission route: the street, the ramp, then the Cathedral deck. */
	float RouteFloorAt(double X)
	{
		const TConstArrayView<FVector> Route = AHSceneryCollision::GetRoute();
		for (int32 Index = 1; Index < Route.Num(); ++Index)
		{
			if (X <= Route[Index].X)
			{
				const double Alpha = FMath::Clamp((X - Route[Index - 1].X) / FMath::Max(1.0, Route[Index].X - Route[Index - 1].X), 0.0, 1.0);
				return static_cast<float>(FMath::Lerp(Route[Index - 1].Z, Route[Index].Z, Alpha));
			}
		}
		return static_cast<float>(Route.Last().Z);
	}

	UTexture2D* MakeTexture(int32 Width, int32 Height, const TArray<FColor>& Pixels, bool bMips)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
		if (!Texture)
		{
			return nullptr;
		}
		Texture->SRGB = true;
		Texture->Filter = bMips ? TF_Trilinear : TF_Bilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		Texture->NeverStream = true;
		FTexturePlatformData* Platform = Texture->GetPlatformData();
		void* Target = Platform->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Target, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
		Platform->Mips[0].BulkData.Unlock();

		// The minimap turns with the player at a third of full size. Without smaller levels to
		// sample from, every thin wall on it would shimmer.
		TArray<FColor> Larger = Pixels;
		for (int32 Level = 1; bMips && Level < 5 && Width > 8 && Height > 8; ++Level)
		{
			const int32 HalfWidth = Width / 2;
			const int32 HalfHeight = Height / 2;
			TArray<FColor> Smaller;
			Smaller.SetNumUninitialized(HalfWidth * HalfHeight);
			for (int32 Y = 0; Y < HalfHeight; ++Y)
			{
				for (int32 X = 0; X < HalfWidth; ++X)
				{
					const FColor& A = Larger[2 * Y * Width + 2 * X];
					const FColor& B = Larger[2 * Y * Width + 2 * X + 1];
					const FColor& C = Larger[(2 * Y + 1) * Width + 2 * X];
					const FColor& D = Larger[(2 * Y + 1) * Width + 2 * X + 1];
					Smaller[Y * HalfWidth + X] = FColor((A.R + B.R + C.R + D.R) / 4, (A.G + B.G + C.G + D.G) / 4, (A.B + B.B + C.B + D.B) / 4, 255);
				}
			}
			FTexture2DMipMap* Mip = new FTexture2DMipMap(HalfWidth, HalfHeight, 1);
			Platform->Mips.Add(Mip);
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			void* MipTarget = Mip->BulkData.Realloc(static_cast<int64>(Smaller.Num()) * sizeof(FColor));
			FMemory::Memcpy(MipTarget, Smaller.GetData(), Smaller.Num() * sizeof(FColor));
			Mip->BulkData.Unlock();
			Larger = MoveTemp(Smaller);
			Width = HalfWidth;
			Height = HalfHeight;
		}
		Texture->UpdateResource();
		return Texture;
	}

	FSlateBrush MakeBrush(UTexture2D* Texture)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2f(Texture->GetSizeX(), Texture->GetSizeY());
		return Brush;
	}
}

void UAHTacticalMapSubsystem::Deinitialize()
{
	Kinds.Reset();
	Ignored.Reset();
	Contacts.Reset();
	Super::Deinitialize();
}

TStatId UAHTacticalMapSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAHTacticalMapSubsystem, STATGROUP_Tickables);
}

EAHMapKind UAHTacticalMapSubsystem::ClassifyMesh(const FString& MeshName)
{
	struct FRule
	{
		const TCHAR* Part;
		EAHMapKind Kind;
	};
	static const FRule Rules[] = {
		{TEXT("MudBase"), EAHMapKind::Ground}, {TEXT("Crater"), EAHMapKind::Ground}, {TEXT("Puddle"), EAHMapKind::Ground},
		{TEXT("RoadSlab"), EAHMapKind::Road}, {TEXT("GroundSlab"), EAHMapKind::Road}, {TEXT("BrokenFloor"), EAHMapKind::Road},
		{TEXT("ChamberFloor"), EAHMapKind::Road}, {TEXT("Curb"), EAHMapKind::Road}, {TEXT("DrainChannel"), EAHMapKind::Road},
		{TEXT("DebrisField"), EAHMapKind::Rubble}, {TEXT("Rubble"), EAHMapKind::Rubble},
		{TEXT("Sandbag"), EAHMapKind::Cover}, {TEXT("Barrier"), EAHMapKind::Cover}, {TEXT("Barricade"), EAHMapKind::Cover},
		{TEXT("TankTrap"), EAHMapKind::Cover}, {TEXT("Trench"), EAHMapKind::Cover}, {TEXT("BlastWall"), EAHMapKind::Cover},
		{TEXT("Crate"), EAHMapKind::Cover}, {TEXT("Barrel"), EAHMapKind::Cover},
		{TEXT("Wreck"), EAHMapKind::Wreck}, {TEXT("Hulk"), EAHMapKind::Wreck}, {TEXT("Gunship"), EAHMapKind::Wreck},
		{TEXT("Artillery"), EAHMapKind::Wreck}};
	for (const FRule& Rule : Rules)
	{
		if (MeshName.Contains(Rule.Part))
		{
			return Rule.Kind;
		}
	}
	return EAHMapKind::Structure;
}

TConstArrayView<FAHMapPlace> UAHTacticalMapSubsystem::GetPlaces()
{
	static const FAHMapPlace Places[] = {
		{TEXT("DISTRICT NINE"), FVector2D(900.0, -620.0)},
		{TEXT("TRANSIT STATION"), FVector2D(4000.0, -620.0)},
		{TEXT("OPEN BATTLEFIELD"), FVector2D(8900.0, -1150.0)},
		{TEXT("CATHEDRAL APPROACH"), FVector2D(12800.0, -430.0)},
		{TEXT("CATHEDRAL"), FVector2D(15700.0, -620.0)},
		{TEXT("FAILSAFE TERMINAL"), FVector2D(18500.0, -760.0)},
		{TEXT("ESCAPE ROUTE"), FVector2D(22400.0, -760.0)}};
	return MakeArrayView(Places);
}

FVector2D UAHTacticalMapSubsystem::GetMapMin() const
{
	return SurveyMin;
}

FVector2D UAHTacticalMapSubsystem::GetMapSize() const
{
	return SurveyMax - SurveyMin;
}

FString UAHTacticalMapSubsystem::GetGridReference(const FVector& Location) const
{
	const int32 Column = FMath::Clamp(FMath::FloorToInt32((Location.X - SurveyMin.X) / GridSpacing), 0, 98);
	const int32 Row = FMath::Clamp(FMath::FloorToInt32((Location.Y - SurveyMin.Y) / GridSpacing), 0, 25);
	return FString::Printf(TEXT("%c%d"), static_cast<TCHAR>(TEXT('A') + Row), Column + 1);
}

void UAHTacticalMapSubsystem::BeginSurvey()
{
	UWorld* World = GetWorld();
	if (!World || bSurveyStarted)
	{
		return;
	}
	Survey.Allocate(SurveyMin, SurveyMax, SurveyCell);
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(FName(TEXT("Phase4Presentation"))))
		{
			TInlineComponentArray<UStaticMeshComponent*> Components;
			It->GetComponents(Components);
			for (const UStaticMeshComponent* Component : Components)
			{
				if (Component && Component->GetStaticMesh() && Component->IsVisible())
				{
					Kinds.Add(Component, ClassifyMesh(Component->GetStaticMesh()->GetName()));
				}
			}
		}
		else if (It->IsA<APawn>() || It->ActorHasTag(FName(TEXT("Phase4GreyboxCollision"))))
		{
			// People move, and the greybox blocks cannot be seen: neither belongs on the map.
			Ignored.Add(*It);
		}
		else if (It->IsA<AAHHallShell>())
		{
			for (UActorComponent* Floor : It->GetComponentsByTag(UPrimitiveComponent::StaticClass(), AAHHallShell::MapRoadTag))
			{
				Kinds.Add(CastChecked<UPrimitiveComponent>(Floor), EAHMapKind::Road);
			}
		}
	}
	NextRow = 0;
	SurveySeconds = 0.0;
	bSurveyStarted = true;
}

void UAHTacticalMapSubsystem::SurveyRow(int32 Row)
{
	const UWorld* World = GetWorld();
	FCollisionQueryParams Surface(FName(TEXT("AHMapSurface")), true);
	FCollisionQueryParams Body(FName(TEXT("AHMapBody")), false);
	for (const TWeakObjectPtr<const AActor>& Actor : Ignored)
	{
		if (const AActor* Resolved = Actor.Get())
		{
			Surface.AddIgnoredActor(Resolved);
			if (Resolved->IsA<APawn>())
			{
				Body.AddIgnoredActor(Resolved);
			}
		}
	}
	// Whoever walks into the level while it is being surveyed is not a wall.
	FCollisionResponseParams Scenery;
	Scenery.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	Scenery.CollisionResponse.SetResponse(ECC_Vehicle, ECR_Ignore);
	// Knee to head of a standing player.
	const FCollisionShape BodyShape = FCollisionShape::MakeBox(FVector(30.0f, 30.0f, 62.0f));
	const double Y = Survey.Min.Y + (Row + 0.5) * Survey.CellSize;
	for (int32 X = 0; X < Survey.Width; ++X)
	{
		const double WorldX = Survey.Min.X + (X + 0.5) * Survey.CellSize;
		const float Floor = RouteFloorAt(WorldX);
		const int32 Cell = Survey.Index(X, Row);
		FHitResult Hit;
		if (World->LineTraceSingleByObjectType(Hit, FVector(WorldX, Y, 45000.0), FVector(WorldX, Y, Floor - 400.0),
			FCollisionObjectQueryParams(ECC_WorldStatic), Surface))
		{
			Survey.Relief[Cell] = static_cast<float>(Hit.ImpactPoint.Z) - Floor;
			const EAHMapKind* Kind = Kinds.Find(Hit.GetComponent());
			Survey.Kind[Cell] = Kind ? *Kind : EAHMapKind::Structure;
		}
		else
		{
			Survey.Relief[Cell] = -60.0f;
			Survey.Kind[Cell] = EAHMapKind::Nothing;
		}
		Survey.Blocked[Cell] = FMath::Abs(Y) > WalkableHalfWidth
			|| World->OverlapBlockingTestByChannel(FVector(WorldX, Y, Floor + 116.0), FQuat::Identity, ECC_Pawn, BodyShape, Body, Scenery) ? 1 : 0;
	}
}

void UAHTacticalMapSubsystem::SurveyUnderRoofs()
{
	const UWorld* World = GetWorld();
	FCollisionQueryParams Surface(FName(TEXT("AHMapFloor")), true);
	for (const TWeakObjectPtr<const AActor>& Actor : Ignored)
	{
		if (const AActor* Resolved = Actor.Get())
		{
			Surface.AddIgnoredActor(Resolved);
		}
	}
	ParallelFor(Survey.Height, [this, World, &Surface](int32 Row)
	{
		const double Y = Survey.Min.Y + (Row + 0.5) * Survey.CellSize;
		for (int32 X = 0; X < Survey.Width; ++X)
		{
			const int32 Cell = Survey.Index(X, Row);
			if (!Survey.Reach[Cell] || Survey.Relief[Cell] <= HeadRoom)
			{
				continue;
			}
			// A body fits here, so nothing solid is between this height and the floor. The relief
			// keeps the roof: the painter shades covered ground by it.
			const double WorldX = Survey.Min.X + (X + 0.5) * Survey.CellSize;
			const float Floor = RouteFloorAt(WorldX);
			FHitResult Hit;
			if (World->LineTraceSingleByObjectType(Hit, FVector(WorldX, Y, Floor + HeadRoom), FVector(WorldX, Y, Floor - 400.0),
				FCollisionObjectQueryParams(ECC_WorldStatic), Surface))
			{
				const EAHMapKind* Kind = Kinds.Find(Hit.GetComponent());
				Survey.Kind[Cell] = Kind ? *Kind : EAHMapKind::Structure;
			}
		}
	});
}

void UAHTacticalMapSubsystem::FinishSurveyNow()
{
	if (!bSurveyStarted || IsSurveyComplete())
	{
		return;
	}
	const int32 First = NextRow;
	ParallelFor(Survey.Height - First, [this, First](int32 Offset) { SurveyRow(First + Offset); });
	NextRow = Survey.Height;
	StartPainting();
}

void UAHTacticalMapSubsystem::StartPainting()
{
	TArray<FVector2D> Seeds;
	const TConstArrayView<FVector> Route = AHSceneryCollision::GetRoute();
	for (int32 Index = 1; Index < Route.Num(); ++Index)
	{
		const int32 Steps = FMath::CeilToInt32(FVector::Dist2D(Route[Index - 1], Route[Index]) / 100.0);
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			Seeds.Add(FVector2D(FMath::Lerp(Route[Index - 1], Route[Index], static_cast<double>(Step) / FMath::Max(1, Steps))));
		}
	}
	Survey.FloodReach(Seeds);
	SurveyUnderRoofs();
	Kinds.Reset();
	Ignored.Reset();
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Map] surveyed %d x %d cells in %.2f s"), Survey.Width, Survey.Height, SurveySeconds);
	if (!FApp::CanEverRender())
	{
		return;
	}
	Painting = Async(EAsyncExecution::ThreadPool, [Copy = Survey]()
	{
		TArray<FColor> Pixels;
		AHMapPainter::Paint(Copy, PixelsPerCell, Pixels);
		return Pixels;
	});
}

void UAHTacticalMapSubsystem::CreateMapTexture(const TArray<FColor>& Pixels)
{
	MapTexture = MakeTexture(Survey.Width * PixelsPerCell, Survey.Height * PixelsPerCell, Pixels, true);
	TArray<FColor> White;
	White.Init(FColor::White, 16);
	FillTexture = MakeTexture(4, 4, White, false);
	if (!MapTexture || !FillTexture)
	{
		MapTexture = nullptr;
		UE_LOG(LogAshesOfHeaven, Error, TEXT("[Map] texture could not be created"));
		return;
	}
	MapBrush = MakeBrush(MapTexture);
	FillBrush = MakeBrush(FillTexture);
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Map] ready"));
}

void UAHTacticalMapSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bSurveyStarted && !IsSurveyComplete())
	{
		// Behind a menu nobody notices a slower frame.
		const double Budget = GetWorld()->IsPaused() ? 0.014 : 0.004;
		const double Start = FPlatformTime::Seconds();
		while (NextRow < Survey.Height && FPlatformTime::Seconds() - Start < Budget)
		{
			const int32 First = NextRow;
			const int32 Rows = FMath::Min(4, Survey.Height - First);
			ParallelFor(Rows, [this, First](int32 Offset) { SurveyRow(First + Offset); });
			NextRow += Rows;
		}
		SurveySeconds += FPlatformTime::Seconds() - Start;
		if (IsSurveyComplete())
		{
			StartPainting();
		}
	}
	if (Painting.IsValid() && Painting.IsReady())
	{
		CreateMapTexture(Painting.Get());
		Painting.Reset();
	}
	if (!GetWorld()->IsPaused())
	{
		ContactElapsed += DeltaTime;
		if (ContactElapsed >= 0.15f)
		{
			ContactElapsed = 0.0f;
			UpdateContacts();
		}
	}
}

void UAHTacticalMapSubsystem::UpdateContacts()
{
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World->GetFirstPlayerController();
	const APawn* Viewer = Controller ? Controller->GetPawn() : nullptr;
	if (!Viewer)
	{
		Contacts.Reset();
		return;
	}
	const double Now = World->GetTimeSeconds();
	const auto Note = [this, Now](AActor* Actor, EAHMapContact Type)
	{
		FAHMapContact* Contact = Contacts.FindByPredicate([Actor](const FAHMapContact& Known) { return Known.Actor == Actor; });
		if (!Contact)
		{
			Contact = &Contacts.AddDefaulted_GetRef();
			Contact->Actor = Actor;
		}
		Contact->Type = Type;
		Contact->Location = Actor->GetActorLocation();
		Contact->Yaw = static_cast<float>(Actor->GetActorRotation().Yaw);
		Contact->LastSeen = Now;
	};
	const FVector Facing = Controller->GetControlRotation().Vector();
	for (TActorIterator<AAHCombatantCharacter> It(World); It; ++It)
	{
		AAHCombatantCharacter* Combatant = *It;
		if (Combatant == Viewer || Combatant->IsPlayerControlled() || Combatant->IsHidden()
			|| !Combatant->GetHealthComponent() || Combatant->GetHealthComponent()->IsDead())
		{
			Contacts.RemoveAll([Combatant](const FAHMapContact& Known) { return Known.Actor == Combatant; });
			continue;
		}
		if (!UAHCombatRulesLibrary::IsHostile(Combatant->GetFaction(), EAHFaction::Player))
		{
			Note(Combatant, EAHMapContact::Friendly);
			continue;
		}
		// An enemy is on the map once the player has actually seen them, and stays at that spot
		// for a few seconds after. Showing all of them would give every ambush away.
		const FVector Offset = Combatant->GetActorLocation() - Viewer->GetActorLocation();
		const bool bInView = Offset.SizeSquared() < FMath::Square(MapSpotRange) && (Offset.GetSafeNormal() | Facing) > 0.45;
		if (bInView && Controller->LineOfSightTo(Combatant))
		{
			Note(Combatant, EAHMapContact::Hostile);
		}
	}
	for (TActorIterator<AAHManticoreVehicle> It(World); It; ++It)
	{
		if (*It != Viewer && !It->IsHidden())
		{
			Note(*It, EAHMapContact::Vehicle);
		}
	}
	for (int32 Index = Contacts.Num() - 1; Index >= 0; --Index)
	{
		FAHMapContact& Contact = Contacts[Index];
		const double Age = Now - Contact.LastSeen;
		Contact.Certainty = static_cast<float>(FMath::Clamp(1.0 - (Age - 1.0) / (ContactMemory - 1.0), 0.0, 1.0));
		if (!Contact.Actor.IsValid() || Contact.Certainty <= 0.0f || (Contact.Actor.Get() == Viewer))
		{
			Contacts.RemoveAt(Index);
		}
	}
}

bool UAHTacticalMapSubsystem::FindObjective(const APawn* Pawn, FVector& OutLocation) const
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UAHChapterSubsystem* Chapter = GameInstance ? GameInstance->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	if (!Chapter || !Pawn || Chapter->IsChapterComplete())
	{
		return false;
	}
	const EAHChapterStage Stage = Chapter->GetStage();
	const FAHStageSpatialDefinition& Definition = AHChapterSpatial::GetStageDefinition(Stage);
	OutLocation = Definition.ObjectiveTargetLocation;
	if (Stage == EAHChapterStage::OtherLucian)
	{
		OutLocation = AHChapterSpatial::GetStageDefinition(EAHChapterStage::Escape).ObjectiveTargetLocation;
	}
	if (Stage == EAHChapterStage::CathedralApproach)
	{
		OutLocation = Pawn->IsA<AAHManticoreVehicle>() ? FVector(11000.0, 0.0, -12.0)
			: (Pawn->GetActorLocation().X < 11400.0 ? FVector(11400.0, 0.0, 50.0) : FVector(14000.0, 0.0, 890.0));
	}
	return Definition.ObjectiveTargetId != NAME_None;
}
