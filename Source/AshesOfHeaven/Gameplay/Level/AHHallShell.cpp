#include "Gameplay/Level/AHHallShell.h"

#include "AshesOfHeaven.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

namespace AHHallLayout
{
	// The opening street runs along +X. South is +Y.
	constexpr float StreetGround = -50.0f;
	constexpr float SouthWallY = 919.0f;
	constexpr float NorthWallY = -989.0f;
	constexpr float SouthFrontY = 1075.0f;
	constexpr float NorthFrontY = -1125.0f;
	constexpr float FirstBlockX = -1550.0f;
	constexpr float BlockPitch = 900.0f;
	constexpr int32 StreetBlockCount = 5;

	// The open battlefield, either side of the vehicle lane.
	constexpr float FirstFieldX = 6750.0f;
	constexpr float FieldPitch = 900.0f;
	constexpr int32 FieldColumns = 6;

	// The Cathedral bays stand on the authored columns: seven a side, 9 m apart, 10.5 m off the route.
	constexpr float DeckTop = 790.0f;
	constexpr float FirstPier = 14200.0f;
	constexpr float PierPitch = 900.0f;
	constexpr int32 PierCount = 7;
	constexpr float PierY = 1050.0f;
	constexpr float WallY = 1240.0f;
	constexpr float FrontX = 13950.0f;
	constexpr float EndX = 19950.0f;

	// The walkway: narrow over the void, then wide from the chamber to the way out.
	constexpr float DeckPitch = 800.0f;
	constexpr float DeckStart = 14000.0f;
	constexpr int32 NarrowDecks = 4;
	constexpr int32 WideDecks = 10;

	// The station roof covers the authored walls from the street to the battlefield.
	constexpr float StationFrontX = 2150.0f;
	constexpr float RoofPitch = 800.0f;
	constexpr int32 RoofCount = 5;
	constexpr float StationEndX = StationFrontX + RoofPitch * RoofCount;
	constexpr float StationSlab = -22.0f;

	// The stair lies on the ramp that BuildCathedralSpatialRoute makes.
	const FVector StairFoot(11400.0f, 0.0f, -50.0f);
	const FVector StairHead(14000.0f, 0.0f, 790.0f);

	/** Slabs on chains, low enough to be over the walkway's head. Each carries a glyph towards the entrance. */
	const FVector HangingSlabs[] = {FVector(15350.0f, 430.0f, 2500.0f), FVector(16700.0f, -470.0f, 2300.0f), FVector(17950.0f, 480.0f, 2700.0f)};

	/** What the travellers left: a piece, where it stands and the box that stops a body. */
	struct FFurniture
	{
		const TCHAR* Mesh;
		float X;
		float Y;
		float Height;
		float Yaw;
		FVector Half;
	};
	constexpr float StationFloor = -20.0f;
	const FVector NameWallHalf(196.0f, 10.0f, 146.0f);
	const FVector RouteMapHalf(190.0f, 10.0f, 113.0f);
	const FVector BenchHalf(150.0f, 32.0f, 46.0f);
	const FVector GateHalf(72.0f, 14.0f, 52.0f);
	const FVector MachineHalf(46.0f, 37.0f, 110.0f);
	const FVector LuggageHalf(55.0f, 40.0f, 30.0f);
	const FFurniture Furniture[] = {
		// The gunship took the other half of the barrier with it.
		{TEXT("Halls/Station_TicketGate"), 2560.0f, 210.0f, 0.0f, 180.0f, GateHalf},
		{TEXT("Halls/Station_TicketGate"), 2560.0f, 300.0f, 0.0f, 180.0f, GateHalf},
		{TEXT("Halls/Station_TicketGate"), 2560.0f, 390.0f, 0.0f, 180.0f, GateHalf},
		{TEXT("Halls/Station_TicketMachine"), 4025.0f, -600.0f, 0.0f, 180.0f, MachineHalf},
		{TEXT("Halls/Station_TicketMachine"), 4135.0f, -630.0f, 0.0f, 180.0f, MachineHalf},
		{TEXT("Halls/Station_TicketMachine"), 4080.0f, 645.0f, 0.0f, 0.0f, MachineHalf},
		{TEXT("Halls/Station_NameWall"), 2990.0f, 512.0f, 30.0f, 0.0f, NameWallHalf},
		{TEXT("Halls/Station_RouteMap"), 3540.0f, 552.0f, 95.0f, 0.0f, RouteMapHalf},
		{TEXT("Halls/Station_RouteMap"), 4535.0f, -578.0f, 110.0f, 180.0f, RouteMapHalf},
		{TEXT("Halls/Station_Bench"), 2960.0f, 330.0f, 0.0f, 0.0f, BenchHalf},
		{TEXT("Halls/Station_Bench"), 3780.0f, 330.0f, 0.0f, 0.0f, BenchHalf},
		{TEXT("Halls/Station_Bench"), 3870.0f, -320.0f, 0.0f, 180.0f, BenchHalf},
		{TEXT("Halls/Station_Bench"), 4600.0f, -330.0f, 0.0f, 180.0f, BenchHalf},
		{TEXT("Halls/Station_Luggage"), 4050.0f, 370.0f, 0.0f, 200.0f, LuggageHalf},
		{TEXT("Halls/Station_Luggage"), 4310.0f, -330.0f, 0.0f, 110.0f, LuggageHalf},
	};

	/** Folder/Name to the package that holds it. */
	FString GetPackage(const TCHAR* MeshPath)
	{
		FString Folder;
		FString Name;
		FString(MeshPath).Split(TEXT("/"), &Folder, &Name);
		return FString::Printf(TEXT("/Game/Ashes/Environment/%s/SM_%s"), *Folder, *Name);
	}

	/** How much of the sky's light is left indoors. */
	constexpr float IndoorSky = 0.22f;
}

const FName AAHHallShell::MapRoadTag(TEXT("AHMapRoad"));

AAHHallShell::AAHHallShell()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> UnlitText(TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"));
	SignMaterial = UnlitText.Get();
}

int32 AAHHallShell::Build(UWorld* World)
{
	if (!World)
	{
		return 0;
	}
	AAHHallShell* Shell = World->SpawnActor<AAHHallShell>();
	if (!Shell)
	{
		return 0;
	}
	const int32 Pieces = Shell->BuildStreet() + Shell->BuildStation() + Shell->BuildField() + Shell->BuildCathedral();
	if (Pieces == 0)
	{
		Shell->Destroy();
	}
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Halls] pieces=%d"), Pieces);
	return Pieces;
}

bool AAHHallShell::IsInstalled(const TCHAR* MeshPath)
{
	return FPackageName::DoesPackageExist(AHHallLayout::GetPackage(MeshPath));
}

TArray<FVector> AAHHallShell::GetGlyphSpots()
{
	TArray<FVector> Spots;
	if (IsInstalled(TEXT("Halls/Cathedral_HangingSlab")))
	{
		for (const FVector& Slab : AHHallLayout::HangingSlabs)
		{
			// Just off the metal plate on the side the player comes from.
			Spots.Add(Slab + FVector(-168.0f, 0.0f, 420.0f));
		}
	}
	return Spots;
}

bool AAHHallShell::IsUnderRoof(const FVector& Location)
{
	using namespace AHHallLayout;
	return (Location.X > FrontX && Location.X < EndX && FMath::Abs(Location.Y) < WallY && Location.Z > DeckTop - 400.0f)
		|| (Location.X > StationFrontX && Location.X < StationEndX && FMath::Abs(Location.Y) < 840.0f && Location.Z < 1000.0f);
}

bool AAHHallShell::Place(const TCHAR* MeshPath, const FVector& Location, float Yaw, float DrawDistance)
{
	if (!IsInstalled(MeshPath))
	{
		return false;
	}
	const FString Package = AHHallLayout::GetPackage(MeshPath);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package)));
	if (!Mesh)
	{
		return false;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetupAttachment(GetRootComponent());
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(Mesh);
	Piece->SetRelativeLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f));
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetGenerateOverlapEvents(false);
	Piece->SetCanEverAffectNavigation(false);
	Piece->SetCullDistance(DrawDistance);
	Piece->RegisterComponent();
	AddInstanceComponent(Piece);
	return true;
}

void AAHHallShell::AddShaft(const FVector& From, const FVector& To)
{
	USpotLightComponent* Shaft = NewObject<USpotLightComponent>(this);
	Shaft->SetupAttachment(GetRootComponent());
	Shaft->SetMobility(EComponentMobility::Movable);
	Shaft->SetRelativeLocationAndRotation(From, (To - From).Rotation());
	Shaft->SetIntensityUnits(ELightUnits::Candelas);
	Shaft->SetIntensity(22000.0f);
	Shaft->SetLightColor(FLinearColor(0.62f, 0.80f, 1.0f));
	Shaft->SetInnerConeAngle(10.0f);
	Shaft->SetOuterConeAngle(26.0f);
	Shaft->SetAttenuationRadius(4200.0f);
	Shaft->SetVolumetricScatteringIntensity(2.0f);
	Shaft->SetCastShadows(false);
	Shaft->SetVisibility(false);
	Shaft->RegisterComponent();
	AddInstanceComponent(Shaft);
	CathedralLights.Add(Shaft);
}

void AAHHallShell::AddLamp(const FVector& Location, const FLinearColor& Color, float Candelas, float Radius, TArray<TObjectPtr<ULightComponent>>& Group)
{
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetupAttachment(GetRootComponent());
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetRelativeLocation(Location);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(Candelas);
	Lamp->SetLightColor(Color);
	Lamp->SetAttenuationRadius(Radius);
	Lamp->SetSourceRadius(40.0f);
	Lamp->SetCastShadows(false);
	Lamp->SetVisibility(false);
	Lamp->RegisterComponent();
	AddInstanceComponent(Lamp);
	Group.Add(Lamp);
}

void AAHHallShell::AddSign(const FVector& Location, const TCHAR* Text, float Size, const FColor& Color)
{
	UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(this);
	Sign->SetupAttachment(GetRootComponent());
	Sign->SetMobility(EComponentMobility::Movable);
	// Lettering faces +X by itself; the player arrives from the other side.
	Sign->SetRelativeLocationAndRotation(Location, FRotator(0.0f, 180.0f, 0.0f));
	if (SignMaterial)
	{
		Sign->SetTextMaterial(SignMaterial);
	}
	Sign->SetText(FText::FromString(Text));
	Sign->SetWorldSize(Size);
	Sign->SetTextRenderColor(Color);
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sign->RegisterComponent();
	AddInstanceComponent(Sign);
}

void AAHHallShell::AddSolid(const FVector& Center, const FVector& HalfSize, float Yaw, bool bBlocksPaths)
{
	UBoxComponent* Solid = NewObject<UBoxComponent>(this);
	Solid->SetupAttachment(GetRootComponent());
	Solid->SetMobility(EComponentMobility::Movable);
	Solid->SetRelativeLocationAndRotation(Center, FRotator(0.0f, Yaw, 0.0f));
	Solid->SetBoxExtent(HalfSize, false);
	Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Solid->SetCollisionObjectType(ECC_WorldStatic);
	Solid->SetCollisionResponseToAllChannels(ECR_Block);
	Solid->SetGenerateOverlapEvents(false);
	Solid->SetCanEverAffectNavigation(bBlocksPaths);
	Solid->RegisterComponent();
	AddInstanceComponent(Solid);
}

void AAHHallShell::AddMapFloor(const FVector& From, const FVector& To, float HalfWidth)
{
	constexpr float HalfThickness = 4.0f;
	const FRotator Slope = (To - From).Rotation();
	UBoxComponent* Floor = NewObject<UBoxComponent>(this);
	Floor->SetupAttachment(GetRootComponent());
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->SetRelativeLocationAndRotation((From + To) * 0.5f - Slope.RotateVector(FVector(0.0f, 0.0f, HalfThickness)), Slope);
	Floor->SetBoxExtent(FVector(FVector::Dist(From, To) * 0.5f, HalfWidth, HalfThickness), false);
	Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Floor->SetCollisionObjectType(ECC_WorldStatic);
	Floor->SetCollisionResponseToAllChannels(ECR_Ignore);
	Floor->SetGenerateOverlapEvents(false);
	Floor->SetCanEverAffectNavigation(false);
	Floor->ComponentTags.Add(MapRoadTag);
	Floor->RegisterComponent();
	AddInstanceComponent(Floor);
}

int32 AAHHallShell::BuildStreet()
{
	using namespace AHHallLayout;
	// Shelled buildings stand right behind the barrier walls. Tall and low alternate on the sunny side,
	// so the light falls on the road between them.
	const TCHAR* const NorthRow[StreetBlockCount] = {
		TEXT("Street/Street_Block_B"), TEXT("Street/Street_Block_A"), TEXT("Street/Street_Block_C"), TEXT("Street/Street_Block_D"), TEXT("Street/Street_Block_B")};
	const TCHAR* const SouthRow[StreetBlockCount] = {
		TEXT("Street/Street_Block_D"), TEXT("Street/Street_Block_A"), TEXT("Street/Street_Block_B"), TEXT("Street/Street_Block_C"), TEXT("Street/Street_Block_A")};
	int32 Pieces = 0;
	for (int32 Block = 0; Block < StreetBlockCount; ++Block)
	{
		const float X = FirstBlockX + Block * BlockPitch;
		Pieces += Place(TEXT("Street/Street_Road"), FVector(X, 0.0f, StreetGround + 20.0f), 0.0f, 9000.0f);
		// Modelled facing -Y.
		if (Place(SouthRow[Block], FVector(X, SouthFrontY, StreetGround)))
		{
			AddSolid(FVector(X, SouthFrontY + 240.0f, StreetGround + 400.0f), FVector(BlockPitch * 0.5f, 240.0f, 400.0f));
			++Pieces;
		}
		if (Place(NorthRow[Block], FVector(X, NorthFrontY, StreetGround), 180.0f))
		{
			AddSolid(FVector(X, NorthFrontY - 240.0f, StreetGround + 400.0f), FVector(BlockPitch * 0.5f, 240.0f, 400.0f));
			++Pieces;
		}
	}
	if (Pieces == 0)
	{
		return 0;
	}
	// Fittings, a lamp and fallen masonry along the barrier walls. Nearest the start there is no
	// barrier wall, so there they dress the buildings themselves.
	const FVector2D Trims[] = {
		{-1550.0f, SouthFrontY}, {-300.0f, SouthWallY}, {600.0f, SouthWallY}, {1500.0f, SouthWallY},
		{-1700.0f, NorthFrontY}, {-780.0f, NorthWallY}, {120.0f, NorthWallY}, {1020.0f, NorthWallY}, {1920.0f, NorthWallY}};
	for (const FVector2D& Trim : Trims)
	{
		const float Side = Trim.Y > 0.0 ? 1.0f : -1.0f;
		const float Yaw = Side > 0.0f ? 0.0f : 180.0f;
		const FVector Base(Trim.X, Trim.Y, StreetGround);
		Pieces += Place(TEXT("Street/Street_WallTrim"), Base, Yaw, 9000.0f);
		Pieces += Place(TEXT("Street/Street_Rubble"), Base, Yaw, 5000.0f);
		AddLamp(Base + FVector(Side * 40.0f, Side * -75.0f, 190.0f), FLinearColor(1.0f, 0.62f, 0.30f), 60.0f, 620.0f, StreetLights);
	}
	return Pieces;
}

int32 AAHHallShell::BuildField()
{
	using namespace AHHallLayout;
	int32 Pieces = 0;
	for (int32 Column = 0; Column < FieldColumns; ++Column)
	{
		const float X = FirstFieldX + Column * FieldPitch;
		for (const float Side : {-1.0f, 1.0f})
		{
			// The inner squares fade out towards the vehicle lane in the middle.
			const float Yaw = Side > 0.0f ? 0.0f : 180.0f;
			Pieces += Place(TEXT("Field/Field_Edge"), FVector(X, Side * FieldPitch, StreetGround), Yaw, 7000.0f);
			Pieces += Place(TEXT("Field/Field_Ground"), FVector(X, Side * FieldPitch * 2.0f, StreetGround), Yaw, 7000.0f);
		}
	}
	if (Pieces == 0)
	{
		return 0;
	}

	// Lines of cover left and right of the lane. The places were worked out against everything that
	// already stands on the field, and keep clear of the lane and of where the enemies appear.
	struct FCoverLine
	{
		float X;
		float Y;
		float Yaw;
		bool bWire;
	};
	const FCoverLine Lines[] = {
		{6620.0f, -1000.0f, 102.0f, true}, {7580.0f, 1040.0f, 102.0f, true}, {8240.0f, -1000.0f, 78.0f, false}, {8540.0f, 980.0f, 96.0f, false},
		{9920.0f, -1000.0f, 78.0f, true}, {10940.0f, 980.0f, 84.0f, true}, {11060.0f, -1000.0f, 78.0f, true}};
	for (const FCoverLine& Line : Lines)
	{
		const FTransform Frame(FRotator(0.0f, Line.Yaw, 0.0f), FVector(Line.X, Line.Y, StreetGround));
		if (Place(TEXT("Field/Field_Parapet"), Frame.GetLocation(), Line.Yaw, 9000.0f))
		{
			AddSolid(Frame.TransformPosition(FVector(0.0f, 10.0f, 50.0f)), FVector(450.0f, 30.0f, 50.0f), Line.Yaw, true);
			++Pieces;
		}
		// The wire lies on the side the enemy comes from.
		const FVector Wire = Frame.TransformPosition(FVector(0.0f, -260.0f, 0.0f));
		if (Line.bWire && Place(TEXT("Field/Field_Wire"), Wire, Line.Yaw + 3.0f, 6000.0f))
		{
			AddSolid(Wire + FVector(0.0f, 0.0f, 50.0f), FVector(450.0f, 40.0f, 50.0f), Line.Yaw + 3.0f, true);
			++Pieces;
		}
	}

	// Shelled fronts, a metre before the blank faces of the ruins around the field.
	struct FFront
	{
		const TCHAR* Mesh;
		float X;
		float Y;
		float Yaw;
	};
	const FFront Fronts[] = {
		{TEXT("Street/Street_Block_B"), 6392.5f, 1552.5f, 6.0f}, {TEXT("Street/Street_Block_A"), 8318.1f, 1499.8f, 11.0f}, {TEXT("Street/Street_Block_C"), 6471.0f, -1591.2f, -176.0f},
		{TEXT("Street/Street_Block_D"), 8644.0f, -1114.2f, -148.0f}, {TEXT("Street/Street_Block_A"), 9734.8f, -1510.0f, 122.0f}};
	for (const FFront& Front : Fronts)
	{
		const FTransform Frame(FRotator(0.0f, Front.Yaw, 0.0f), FVector(Front.X, Front.Y, StreetGround));
		if (Place(Front.Mesh, Frame.GetLocation(), Front.Yaw))
		{
			AddSolid(Frame.TransformPosition(FVector(0.0f, 60.0f, 400.0f)), FVector(BlockPitch * 0.5f, 60.0f, 400.0f), Front.Yaw, true);
			++Pieces;
		}
	}

	const FVector Craters[] = {FVector(7350.0f, -260.0f, StreetGround), FVector(9050.0f, 180.0f, StreetGround), FVector(10450.0f, -200.0f, StreetGround)};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Craters); ++Index)
	{
		Pieces += Place(TEXT("Field/Field_Crater"), Craters[Index], Index * 130.0f, 7000.0f);
	}

	const FVector2D Trees[] = {
		FVector2D(6450.0, -1230.0), FVector2D(6700.0, 630.0), FVector2D(7180.0, -1670.0), FVector2D(7250.0, 1660.0), FVector2D(7730.0, -630.0),
		FVector2D(8000.0, 1350.0), FVector2D(8040.0, -1840.0), FVector2D(8330.0, -1210.0), FVector2D(8930.0, 1370.0), FVector2D(9650.0, -930.0),
		FVector2D(9800.0, 1300.0), FVector2D(9940.0, 1910.0), FVector2D(10080.0, -1630.0), FVector2D(10590.0, 1180.0)};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Trees); ++Index)
	{
		const FVector Base(Trees[Index].X, Trees[Index].Y, StreetGround);
		if (Place(Index % 2 == 0 ? TEXT("Field/Field_Tree_A") : TEXT("Field/Field_Tree_B"), Base, Index * 77.0f))
		{
			AddSolid(Base + FVector(0.0f, 0.0f, 130.0f), FVector(20.0f, 20.0f, 130.0f), 0.0f, true);
			++Pieces;
		}
	}
	return Pieces;
}

int32 AAHHallShell::BuildCathedral()
{
	using namespace AHHallLayout;
	int32 Pieces = 0;
	for (int32 Bay = 0; Bay < PierCount; ++Bay)
	{
		const float X = FirstPier + Bay * PierPitch;
		for (const float Side : {-1.0f, 1.0f})
		{
			// Modelled for the +Y side, facing the route.
			const float Yaw = Side > 0.0f ? 0.0f : 180.0f;
			Pieces += Place(TEXT("Halls/Cathedral_Pier"), FVector(X, Side * PierY, DeckTop), Yaw);
			Pieces += Place(TEXT("Halls/Cathedral_Wall"), FVector(X + PierPitch * 0.5f, Side * WallY, DeckTop), Yaw);
		}
		Pieces += Place(TEXT("Halls/Cathedral_Vault"), FVector(X, 0.0f, DeckTop));
	}
	if (Place(TEXT("Halls/Cathedral_Stair"), StairFoot))
	{
		++Pieces;
		AddMapFloor(StairFoot, StairHead, 300.0f);
		// The side walls, in lengths that follow the slope.
		constexpr int32 Lengths = 13;
		for (int32 Index = 0; Index < Lengths; ++Index)
		{
			const FVector Middle = FMath::Lerp(StairFoot, StairHead, (Index + 0.5) / Lengths);
			for (const float Side : {-1.0f, 1.0f})
			{
				AddSolid(Middle + FVector(0.0f, Side * 338.0f, 10.0f), FVector(100.0f, 36.0f, 90.0f));
			}
		}
		// The light strips on the posts, one lamp for both sides, and the cold glow of the hall
		// falling out through the front.
		constexpr int32 Posts = 6;
		for (int32 Index = 0; Index < Posts; ++Index)
		{
			const FVector Between = FMath::Lerp(StairFoot, StairHead, (60.0 + 480.0 * Index) / (StairHead.X - StairFoot.X));
			AddLamp(Between + FVector(0.0f, 0.0f, 240.0f), FLinearColor(0.42f, 0.86f, 0.95f), 80.0f, 900.0f, StairLights);
		}
		AddLamp(FVector(FrontX - 260.0f, 0.0f, DeckTop + 760.0f), FLinearColor(0.60f, 0.80f, 1.0f), 1200.0f, 2800.0f, StairLights);
	}
	for (int32 Index = 0; Index < NarrowDecks + WideDecks; ++Index)
	{
		const FVector Middle(DeckStart + (Index + 0.5f) * DeckPitch, 0.0f, DeckTop);
		// Turned end for end every other time, so the same slabs don't repeat in view.
		Pieces += Place(Index < NarrowDecks ? TEXT("Halls/Cathedral_Deck") : TEXT("Halls/Cathedral_DeckWide"), Middle, Index % 2 == 0 ? 0.0f : 180.0f);
	}
	if (IsInstalled(TEXT("Halls/Cathedral_DeckWide")))
	{
		const FVector Chamber(DeckStart + NarrowDecks * DeckPitch, 0.0f, DeckTop);
		AddMapFloor(FVector(DeckStart, 0.0f, DeckTop), Chamber, 300.0f);
		AddMapFloor(Chamber, Chamber + FVector(WideDecks * DeckPitch, 0.0f, 0.0f), 600.0f);
	}
	for (const float Yaw : {0.0f, 180.0f})
	{
		Pieces += Place(TEXT("Halls/Cathedral_RailEnd"), FVector(DeckStart + NarrowDecks * DeckPitch - 15.0f, 0.0f, DeckTop), Yaw);
	}
	Pieces += Place(TEXT("Halls/Cathedral_Front"), FVector(FrontX, 0.0f, DeckTop), 180.0f);
	Pieces += Place(TEXT("Halls/Cathedral_End"), FVector(EndX, 0.0f, DeckTop));
	for (const FVector& Hanging : HangingSlabs)
	{
		Pieces += Place(TEXT("Halls/Cathedral_HangingSlab"), Hanging);
	}
	if (Pieces == 0)
	{
		return 0;
	}
	for (int32 Bay = 0; Bay < PierCount - 1; ++Bay)
	{
		// From each tall window across the hall. They alternate, so the deck is lit in pools.
		const float X = FirstPier + (Bay + 0.5f) * PierPitch;
		const float Side = Bay % 2 == 0 ? 1.0f : -1.0f;
		AddShaft(FVector(X, Side * 690.0f, DeckTop + 2500.0f), FVector(X + 220.0f, Side * -160.0f, DeckTop));
		AddShaft(FVector(X, Side * -690.0f, DeckTop + 2700.0f), FVector(X - 120.0f, Side * 760.0f, DeckTop + 1100.0f));
	}
	// The sigil over the way out.
	AddLamp(FVector(EndX - 520.0f, 0.0f, DeckTop + 2560.0f), FLinearColor(0.55f, 0.78f, 1.0f), 9000.0f, 3600.0f, CathedralLights);
	return Pieces;
}

int32 AAHHallShell::BuildStation()
{
	using namespace AHHallLayout;
	int32 Pieces = 0;
	for (int32 Bay = 0; Bay < RoofCount; ++Bay)
	{
		const float X = StationFrontX + (Bay + 0.5f) * RoofPitch;
		Pieces += Place(TEXT("Halls/Station_Roof"), FVector(X, 0.0f, 0.0f));
		Pieces += Place(TEXT("Halls/Station_Floor"), FVector(X, 0.0f, StationSlab), Bay % 2 == 0 ? 0.0f : 180.0f);
	}
	if (Pieces == 0)
	{
		return 0;
	}
	Pieces += Place(TEXT("Halls/Station_Portal"), FVector(StationFrontX, 0.0f, 0.0f));
	Pieces += Place(TEXT("Halls/Station_Portal"), FVector(StationEndX, 0.0f, 0.0f), 180.0f);

	for (const FFurniture& Item : Furniture)
	{
		const FVector Foot(Item.X, Item.Y, StationFloor + Item.Height);
		if (Place(Item.Mesh, Foot, Item.Yaw))
		{
			++Pieces;
			AddSolid(Foot + FVector(0.0f, 0.0f, Item.Half.Z), Item.Half, Item.Yaw, true);
		}
	}

	const TCHAR* const BaySigns[RoofCount] = {
		TEXT("NORTH LINE   PLATFORM 02"), TEXT("CIVIL DEFENSE   EVACUATION"), TEXT("SERVICE SUSPENDED"),
		TEXT("ALL TRAINS   DO NOT BOARD"), TEXT("EXIT   DISTRICT NINE")};
	for (int32 Bay = 0; Bay < RoofCount; ++Bay)
	{
		const float X = StationFrontX + (Bay + 0.5f) * RoofPitch;
		// The third bay lost its power and runs on the emergency lamp.
		const bool bEmergency = Bay == 2;
		AddLamp(FVector(X, 0.0f, 840.0f), bEmergency ? FLinearColor(1.0f, 0.12f, 0.05f) : FLinearColor(1.0f, 0.66f, 0.36f),
			bEmergency ? 1400.0f : 3200.0f, 1700.0f, StationLights);
		AddSign(FVector(X - 180.0f, 0.0f, 750.0f), BaySigns[Bay], 34.0f, bEmergency ? FColor(255, 70, 40) : FColor(255, 190, 100));
	}
	AddSign(FVector(StationFrontX - 146.0f, 0.0f, 1135.0f), TEXT("EREBUS TRANSIT"), 120.0f, FColor(255, 214, 160));
	return Pieces;
}

void AAHHallShell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && !bWatched)
	{
		LightFor(Player->GetActorLocation(), DeltaSeconds * 0.8f);
	}
}

void AAHHallShell::Watch(const FVector& Location)
{
	bWatched = true;
	LightFor(Location, 1.0f);
}

void AAHHallShell::StopWatching()
{
	bWatched = false;
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		LightFor(Player->GetActorLocation(), 1.0f);
	}
}

void AAHHallShell::LightFor(const FVector& Location, float Change)
{
	// Lights are only worth their cost where they can be seen.
	const auto Switch = [&Location](TArray<TObjectPtr<ULightComponent>>& Group, float From, float To)
	{
		const bool bOn = Location.X > From && Location.X < To;
		for (ULightComponent* Light : Group)
		{
			if (Light && Light->GetVisibleFlag() != bOn)
			{
				Light->SetVisibility(bOn);
			}
		}
	};
	Switch(StreetLights, -10000.0f, AHHallLayout::StationFrontX + 1500.0f);
	Switch(CathedralLights, AHHallLayout::FrontX - 2600.0f, AHHallLayout::EndX + 1500.0f);
	Switch(StairLights, static_cast<float>(AHHallLayout::StairFoot.X) - 3600.0f, AHHallLayout::FrontX + 1500.0f);
	Switch(StationLights, AHHallLayout::StationFrontX - 3600.0f, AHHallLayout::StationEndX + 2500.0f);

	if (!SkyLight)
	{
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
		{
			SkyLight = It->GetLightComponent();
			OutdoorSkyIntensity = SkyLight ? SkyLight->Intensity : 0.0f;
			break;
		}
		if (!SkyLight)
		{
			return;
		}
	}
	const float Target = IsUnderRoof(Location) ? 1.0f : 0.0f;
	if (!FMath::IsNearlyEqual(IndoorAlpha, Target, 0.001f))
	{
		IndoorAlpha = FMath::FInterpConstantTo(IndoorAlpha, Target, 1.0f, Change);
		SkyLight->SetIntensity(OutdoorSkyIntensity * FMath::Lerp(1.0f, AHHallLayout::IndoorSky, IndoorAlpha));
	}
}
