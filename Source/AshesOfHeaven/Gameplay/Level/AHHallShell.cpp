#include "Gameplay/Level/AHHallShell.h"

#include "AshesOfHeaven.h"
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
	// The Cathedral bays stand on the authored columns: seven a side, 9 m apart, 10.5 m off the route.
	constexpr float DeckTop = 790.0f;
	constexpr float FirstPier = 14200.0f;
	constexpr float PierPitch = 900.0f;
	constexpr int32 PierCount = 7;
	constexpr float PierY = 1050.0f;
	constexpr float WallY = 1240.0f;
	constexpr float FrontX = 13950.0f;
	constexpr float EndX = 19950.0f;

	// The station roof covers the authored walls from the street to the battlefield.
	constexpr float StationFrontX = 2150.0f;
	constexpr float RoofPitch = 800.0f;
	constexpr int32 RoofCount = 5;
	constexpr float StationEndX = StationFrontX + RoofPitch * RoofCount;

	/** How much of the sky's light is left indoors. */
	constexpr float IndoorSky = 0.22f;
}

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
	const int32 Pieces = Shell->BuildCathedral() + Shell->BuildStation();
	if (Pieces == 0)
	{
		Shell->Destroy();
	}
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Halls] pieces=%d"), Pieces);
	return Pieces;
}

bool AAHHallShell::IsUnderRoof(const FVector& Location)
{
	using namespace AHHallLayout;
	return (Location.X > FrontX && Location.X < EndX && FMath::Abs(Location.Y) < WallY && Location.Z > DeckTop - 400.0f)
		|| (Location.X > StationFrontX && Location.X < StationEndX && FMath::Abs(Location.Y) < 840.0f && Location.Z < 1000.0f);
}

bool AAHHallShell::Place(const TCHAR* MeshName, const FVector& Location, float Yaw)
{
	const FString Package = FString::Printf(TEXT("/Game/Ashes/Environment/Halls/SM_%s"), MeshName);
	if (!FPackageName::DoesPackageExist(Package))
	{
		return false;
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.SM_%s"), *Package, MeshName));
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
			Pieces += Place(TEXT("Cathedral_Pier"), FVector(X, Side * PierY, DeckTop), Yaw);
			Pieces += Place(TEXT("Cathedral_Wall"), FVector(X + PierPitch * 0.5f, Side * WallY, DeckTop), Yaw);
		}
		Pieces += Place(TEXT("Cathedral_Vault"), FVector(X, 0.0f, DeckTop));
	}
	Pieces += Place(TEXT("Cathedral_Front"), FVector(FrontX, 0.0f, DeckTop), 180.0f);
	Pieces += Place(TEXT("Cathedral_End"), FVector(EndX, 0.0f, DeckTop));
	for (const FVector& Hanging : {FVector(15350.0f, 430.0f, 3500.0f), FVector(16700.0f, -470.0f, 3300.0f), FVector(17950.0f, 480.0f, 3700.0f)})
	{
		Pieces += Place(TEXT("Cathedral_HangingSlab"), Hanging);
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
		Pieces += Place(TEXT("Station_Roof"), FVector(StationFrontX + (Bay + 0.5f) * RoofPitch, 0.0f, 0.0f));
	}
	if (Pieces == 0)
	{
		return 0;
	}
	Pieces += Place(TEXT("Station_Portal"), FVector(StationFrontX, 0.0f, 0.0f));
	Pieces += Place(TEXT("Station_Portal"), FVector(StationEndX, 0.0f, 0.0f), 180.0f);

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
	if (!Player)
	{
		return;
	}
	const FVector Location = Player->GetActorLocation();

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
	Switch(CathedralLights, AHHallLayout::FrontX - 2600.0f, AHHallLayout::EndX + 1500.0f);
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
		IndoorAlpha = FMath::FInterpConstantTo(IndoorAlpha, Target, DeltaSeconds, 0.8f);
		SkyLight->SetIntensity(OutdoorSkyIntensity * FMath::Lerp(1.0f, AHHallLayout::IndoorSky, IndoorAlpha));
	}
}
