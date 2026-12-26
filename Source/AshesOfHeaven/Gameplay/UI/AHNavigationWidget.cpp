#include "Gameplay/UI/AHNavigationWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Map/AHMapCanvas.h"
#include "Gameplay/Map/AHTacticalMapSubsystem.h"
#include "Gameplay/UI/AHCombatHUD.h"
#include "Gameplay/UI/AHUIPalette.h"
#include "Gameplay/Vehicles/AHManticoreVehicle.h"
#include "Platform/AHPlatformManagerSubsystem.h"

namespace
{
	const FVector2f MinimapSize(248.0f, 216.0f);
	constexpr float MinimapLeft = 36.0f;
	/** Clears the armour and health readout under it. */
	constexpr float MinimapBottom = 126.0f;
	constexpr float CompassTop = 24.0f;
	constexpr float CompassHalfWidth = 310.0f;
	constexpr float CompassHalfAngle = 58.0f;

	FString DistanceText(double Centimetres)
	{
		return FString::Printf(TEXT("%d M"), FMath::RoundToInt32(Centimetres / 100.0));
	}

	/** Where the line from Inside to Point leaves the box, or Point itself when it is inside. */
	FVector2f ClampToBox(const FVector2f& Inside, const FVector2f& Point, const FVector2f& Min, const FVector2f& Max, bool& bOutClamped)
	{
		const FVector2f Offset = Point - Inside;
		float Part = 1.0f;
		if (Offset.X > UE_KINDA_SMALL_NUMBER) Part = FMath::Min(Part, (Max.X - Inside.X) / Offset.X);
		if (Offset.X < -UE_KINDA_SMALL_NUMBER) Part = FMath::Min(Part, (Min.X - Inside.X) / Offset.X);
		if (Offset.Y > UE_KINDA_SMALL_NUMBER) Part = FMath::Min(Part, (Max.Y - Inside.Y) / Offset.Y);
		if (Offset.Y < -UE_KINDA_SMALL_NUMBER) Part = FMath::Min(Part, (Min.Y - Inside.Y) / Offset.Y);
		bOutClamped = Part < 1.0f;
		return Inside + Offset * FMath::Max(0.0f, Part);
	}
}

void UAHNavigationWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const APlayerController* Controller = GetOwningPlayer();
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	const AAHCombatHUD* HUD = Controller ? Cast<AAHCombatHUD>(Controller->GetHUD()) : nullptr;
	const UAHTacticalMapSubsystem* Map = GetWorld() ? GetWorld()->GetSubsystem<UAHTacticalMapSubsystem>() : nullptr;
	const bool bShow = Pawn && Map && HUD && HUD->IsGameplayPresentationVisible() && !HUD->IsMissionCompleteDisplayed();
	Presence = FMath::FInterpConstantTo(Presence, bShow ? 1.0f : 0.0f, InDeltaTime, bShow ? 2.5f : 8.0f);
	if (!bShow)
	{
		return;
	}
	PawnLocation = Pawn->GetActorLocation();
	PawnYaw = static_cast<float>(Pawn->GetActorRotation().Yaw);
	ViewYaw = static_cast<float>(Controller->GetControlRotation().Yaw);
	if (const APlayerCameraManager* Camera = Controller->PlayerCameraManager)
	{
		ViewYaw = static_cast<float>(Camera->GetCameraRotation().Yaw);
		FieldOfView = Camera->GetFOVAngle();
	}
	bHasObjective = Map->FindObjective(Pawn, Objective);
	if (const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
	{
		bObjectiveEndsLevel = AHCampaignLevels::IsHeadingForEnd(Chapter->GetStage());
		LevelEnd = AHCampaignLevels::GetEnd(AHCampaignLevels::FindLevel(Chapter->GetStage()));
	}
	Reach = FMath::FInterpTo(Reach, Pawn->IsA<AAHManticoreVehicle>() ? 6200.0f : 3600.0f, InDeltaTime, 2.0f);
	const UAHPlatformManagerSubsystem* Platform = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHPlatformManagerSubsystem>() : nullptr;
	bTouchLayout = Platform && Platform->ShouldUseTouchControls();
}

int32 UAHNavigationWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UAHTacticalMapSubsystem* Map = GetWorld() ? GetWorld()->GetSubsystem<UAHTacticalMapSubsystem>() : nullptr;
	if (Presence <= 0.0f || !Map || !Map->IsMapReady())
	{
		return Layer;
	}
	FAHMapCanvas Canvas(AllottedGeometry, OutDrawElements, Layer, Presence * InWidgetStyle.GetColorAndOpacityTint().A, Map->GetFillBrush());
	const FVector2f Screen(AllottedGeometry.GetLocalSize());
	PaintWaypoint(Canvas, Screen);
	PaintCompass(Canvas, Screen);
	PaintMinimap(Canvas, Screen, *Map);
	return Canvas.GetLayer();
}

void UAHNavigationWidget::PaintCompass(FAHMapCanvas& Canvas, const FVector2f& Screen) const
{
	const float Middle = Screen.X * 0.5f;
	const float PerDegree = CompassHalfWidth / CompassHalfAngle;
	const float Heading = HeadingFromYaw(ViewYaw);

	// A dark band that thins out to nothing at both ends.
	const FLinearColor Dark = AHUIPalette::WithAlpha(AHUIPalette::Ink, 0.55f);
	const FLinearColor Nothing = AHUIPalette::WithAlpha(AHUIPalette::Ink, 0.0f);
	for (const float Side : {-1.0f, 1.0f})
	{
		const FVector2f Inner(Middle, CompassTop);
		const FVector2f Outer(Middle + Side * (CompassHalfWidth + 30.0f), CompassTop);
		Canvas.Shade({Inner, Outer, Outer + FVector2f(0.0f, 36.0f), Inner + FVector2f(0.0f, 36.0f)}, {Dark, Nothing, Nothing, Dark});
	}

	const auto Presence01 = [](float Offset) { return FMath::Clamp((CompassHalfAngle - FMath::Abs(Offset)) / 20.0f, 0.0f, 1.0f); };
	static const TCHAR* const Names[] = {TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW")};
	const int32 First = FMath::CeilToInt32((Heading - CompassHalfAngle) / 5.0f);
	const int32 Last = FMath::FloorToInt32((Heading + CompassHalfAngle) / 5.0f);
	for (int32 Step = First; Step <= Last; ++Step)
	{
		const float Offset = Step * 5.0f - Heading;
		const float Alpha = Presence01(Offset);
		if (Alpha <= 0.0f)
		{
			continue;
		}
		const float X = Middle + Offset * PerDegree;
		const int32 Bearing = ((Step * 5) % 360 + 360) % 360;
		if (Bearing % 45 == 0)
		{
			const bool bCardinal = Bearing % 90 == 0;
			Canvas.Text(Names[Bearing / 45], FVector2f(X, CompassTop + 17.0f), bCardinal ? 15.0f : 11.0f,
				AHUIPalette::WithAlpha(AHUIPalette::Bone, Alpha * (bCardinal ? 1.0f : 0.8f)), FVector2f(0.5f, 0.5f));
		}
		else if (Bearing % 15 == 0)
		{
			Canvas.Text(FString::FromInt(Bearing), FVector2f(X, CompassTop + 18.0f), 8.0f,
				AHUIPalette::WithAlpha(AHUIPalette::Cool, Alpha * 0.85f), FVector2f(0.5f, 0.5f), false);
		}
		else
		{
			Canvas.Box(FVector2f(X - 0.7f, CompassTop + 14.0f), FVector2f(X + 0.7f, CompassTop + 21.0f), AHUIPalette::WithAlpha(AHUIPalette::Cool, Alpha * 0.45f));
		}
	}

	if (const UAHTacticalMapSubsystem* Map = GetWorld()->GetSubsystem<UAHTacticalMapSubsystem>())
	{
		for (const FAHMapContact& Contact : Map->GetContacts())
		{
			if (Contact.Type != EAHMapContact::Hostile) continue;
			const float Offset = FMath::FindDeltaAngleDegrees(ViewYaw, static_cast<float>((Contact.Location - PawnLocation).Rotation().Yaw));
			const float Alpha = Presence01(Offset) * Contact.Certainty;
			if (Alpha > 0.0f)
			{
				const float X = Middle + Offset * PerDegree;
				Canvas.Fill({FVector2f(X - 4.5f, CompassTop - 3.0f), FVector2f(X + 4.5f, CompassTop - 3.0f), FVector2f(X, CompassTop + 5.0f)},
					AHUIPalette::WithAlpha(AHUIPalette::Alert, Alpha));
			}
		}
	}

	// Current heading, under a notch in the middle of the strip.
	Canvas.Fill({FVector2f(Middle - 6.0f, CompassTop + 38.0f), FVector2f(Middle + 6.0f, CompassTop + 38.0f), FVector2f(Middle, CompassTop + 31.0f)}, AHUIPalette::Bone);
	Canvas.Text(FString::Printf(TEXT("%03d"), FMath::RoundToInt32(Heading) % 360), FVector2f(Middle, CompassTop + 48.0f), 10.0f, AHUIPalette::Bone, FVector2f(0.5f, 0.5f));

	if (bHasObjective)
	{
		const float Offset = FMath::FindDeltaAngleDegrees(ViewYaw, static_cast<float>((Objective - PawnLocation).Rotation().Yaw));
		const float X = Middle + FMath::Clamp(Offset, -CompassHalfAngle, CompassHalfAngle) * PerDegree;
		Canvas.Diamond(FVector2f(X, CompassTop + 1.0f), 7.0f, AHUIPalette::Amber);
	}
}

void UAHNavigationWidget::PaintMinimap(FAHMapCanvas& Canvas, const FVector2f& Screen, const UAHTacticalMapSubsystem& Map) const
{
	const FVector2f Min(MinimapLeft, bTouchLayout ? 150.0f : Screen.Y - MinimapBottom - MinimapSize.Y);
	const FVector2f Max = Min + MinimapSize;

	FAHMapView View;
	View.Centre = FVector2D(PawnLocation.X, PawnLocation.Y);
	// Below the middle: what is ahead matters more than what is behind.
	View.Origin = FVector2f((Min.X + Max.X) * 0.5f, FMath::Lerp(Min.Y, Max.Y, 0.64f));
	View.Scale = MinimapSize.X * 0.5f / Reach;
	View.UpYaw = ViewYaw;

	Canvas.Box(Min - FVector2f(5.0f), Max + FVector2f(5.0f), FLinearColor(0.0f, 0.0f, 0.0f, 0.34f), 9.0f);
	const FVector2f Corners[] = {Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y)};
	Canvas.Picture(Map.GetMapBrush(), Map.GetMapMin(), Map.GetMapSize(), View, Corners, FLinearColor(1.0f, 1.0f, 1.0f, 0.94f));

	// What the player is looking at.
	{
		const float Half = FMath::DegreesToRadians(FMath::Clamp(FieldOfView, 30.0f, 110.0f) * 0.5f);
		constexpr float Length = 118.0f;
		constexpr int32 Slices = 8;
		for (int32 Slice = 0; Slice < Slices; ++Slice)
		{
			const float From = FMath::Lerp(-Half, Half, static_cast<float>(Slice) / Slices);
			const float To = FMath::Lerp(-Half, Half, static_cast<float>(Slice + 1) / Slices);
			const FLinearColor Near = AHUIPalette::WithAlpha(AHUIPalette::Bone, 0.24f);
			const FLinearColor Far = AHUIPalette::WithAlpha(AHUIPalette::Bone, 0.0f);
			Canvas.Shade({View.Origin, View.Origin + FVector2f(FMath::Sin(From), -FMath::Cos(From)) * Length,
				View.Origin + FVector2f(FMath::Sin(To), -FMath::Cos(To)) * Length}, {Near, Far, Far});
		}
	}

	const FVector2f Rim(9.0f);
	const auto Inside = [&Min, &Max, &Rim](const FVector2f& Point)
	{
		return Point.X > Min.X + Rim.X && Point.X < Max.X - Rim.X && Point.Y > Min.Y + Rim.Y && Point.Y < Max.Y - Rim.Y;
	};
	if (bHasObjective)
	{
		bool bClamped = false;
		const FVector2f At = ClampToBox(View.Origin, View.ToScreen(Objective), Min + Rim, Max - Rim, bClamped);
		Canvas.Dashes(View.Origin, At, 1.6f, 5.0f, 5.0f, 0.0f, AHUIPalette::WithAlpha(AHUIPalette::Amber, 0.55f));
	}
	if (const FVector2f End = View.ToScreen(LevelEnd); !LevelEnd.IsZero() && Inside(End - FVector2f(0.0f, 20.0f)) && Inside(End))
	{
		Canvas.Flag(End, 20.0f, AHUIPalette::Bone);
	}
	for (const FAHMapContact& Contact : Map.GetContacts())
	{
		const FVector2f At = View.ToScreen(Contact.Location);
		if (!Inside(At))
		{
			continue;
		}
		if (Contact.Type == EAHMapContact::Hostile)
		{
			Canvas.Disc(At, 6.4f, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Contact.Certainty));
			Canvas.Disc(At, 4.4f, AHUIPalette::WithAlpha(FLinearColor::FromSRGBColor(FColor(0xE0, 0x5A, 0x46)), Contact.Certainty));
		}
		else
		{
			Canvas.Arrow(At, View.Direction(Contact.Yaw), Contact.Type == EAHMapContact::Vehicle ? 10.0f : 7.0f,
				AHUIPalette::WithAlpha(FLinearColor::FromSRGBColor(FColor(0x7F, 0xB8, 0xC8)), Contact.Certainty));
		}
	}
	if (bHasObjective)
	{
		bool bClamped = false;
		const FVector2f At = ClampToBox(View.Origin, View.ToScreen(Objective), Min + Rim, Max - Rim, bClamped);
		Canvas.Diamond(At, bClamped ? 7.0f : 8.5f, AHUIPalette::Amber);
	}
	Canvas.Arrow(View.Origin, FVector2f(0.0f, -1.0f), 10.0f, FLinearColor::White);

	// North on the rim, then the frame and the grid square.
	{
		bool bClamped = false;
		const FVector2f North = ClampToBox((Min + Max) * 0.5f, (Min + Max) * 0.5f + View.Direction(-90.0f) * 1000.0f, Min + FVector2f(10.0f), Max - FVector2f(10.0f), bClamped);
		Canvas.Disc(North, 8.0f, AHUIPalette::WithAlpha(AHUIPalette::Ink, 0.85f));
		Canvas.Text(TEXT("N"), North, 9.0f, AHUIPalette::Bone, FVector2f(0.5f, 0.5f));
	}
	Canvas.Frame(Min, Max, 1.5f, AHUIPalette::WithAlpha(AHUIPalette::Cool, 0.55f));
	for (const FVector2f& Corner : Corners)
	{
		const FVector2f In((Corner.X == Min.X ? 1.0f : -1.0f), (Corner.Y == Min.Y ? 1.0f : -1.0f));
		const FVector2f AlongX = Corner + FVector2f(In.X * 16.0f, In.Y * 2.5f);
		const FVector2f AlongY = Corner + FVector2f(In.X * 2.5f, In.Y * 16.0f);
		Canvas.Box(FVector2f::Min(Corner, AlongX), FVector2f::Max(Corner, AlongX), AHUIPalette::Bone);
		Canvas.Box(FVector2f::Min(Corner, AlongY), FVector2f::Max(Corner, AlongY), AHUIPalette::Bone);
	}
	Canvas.Text(Map.GetGridReference(PawnLocation), FVector2f(Max.X - 8.0f, Max.Y - 6.0f), 11.0f, AHUIPalette::Bone, FVector2f(1.0f, 1.0f));
	if (!bTouchLayout)
	{
		Canvas.Text(TEXT("[M] MAP"), FVector2f(Min.X + 8.0f, Max.Y - 6.0f), 9.0f, AHUIPalette::WithAlpha(AHUIPalette::Cool, 0.9f), FVector2f(0.0f, 1.0f), false);
	}
}

void UAHNavigationWidget::PaintWaypoint(FAHMapCanvas& Canvas, const FVector2f& Screen) const
{
	APlayerController* Controller = GetOwningPlayer();
	if (!bHasObjective || !Controller || !Controller->PlayerCameraManager)
	{
		return;
	}
	const FVector Target(Objective.X, Objective.Y, Objective.Z + 90.0);
	const double Distance = FVector::Dist2D(PawnLocation, Objective);
	const FVector Local = Controller->PlayerCameraManager->GetCameraRotation().UnrotateVector(Target - Controller->PlayerCameraManager->GetCameraLocation());
	const FVector2f Middle = Screen * 0.5f;
	const FVector2f Limit(Screen.X * 0.43f, Screen.Y * 0.34f);

	FVector2f At = Middle;
	bool bOff = true;
	FVector2D Projected;
	if (Local.X > 10.0 && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, Target, Projected, false))
	{
		At = FVector2f(Projected);
		bOff = FMath::Square((At.X - Middle.X) / Limit.X) + FMath::Square((At.Y - Middle.Y) / Limit.Y) > 1.0f;
	}
	FVector2f Direction(0.0f, 1.0f);
	if (bOff)
	{
		// Out of view: ride an ellipse near the edge, on the side to turn to.
		Direction = FVector2f(static_cast<float>(Local.Y), Local.X > 10.0 ? static_cast<float>(-Local.Z) : FMath::Abs(static_cast<float>(Local.Y)) * 0.25f).GetSafeNormal();
		if (Direction.IsNearlyZero()) Direction = FVector2f(1.0f, 0.0f);
		const float Radius = 1.0f / FMath::Sqrt(FMath::Square(Direction.X / Limit.X) + FMath::Square(Direction.Y / Limit.Y));
		At = Middle + Direction * Radius;
	}

	// Out of the way when it would cover the fight, gone once the player is standing on it.
	const float FromAim = (At - Middle).Size();
	const float Alpha = FMath::Clamp(static_cast<float>((Distance - 300.0) / 400.0), 0.0f, 1.0f) * FMath::Lerp(0.30f, 1.0f, FMath::Clamp((FromAim - 40.0f) / 110.0f, 0.0f, 1.0f));
	if (Alpha <= 0.0f)
	{
		return;
	}
	const FLinearColor Colour = AHUIPalette::WithAlpha(FLinearColor::FromSRGBColor(FColor(0xE6, 0xA9, 0x5C)), Alpha);
	const float Beat = FMath::Frac(static_cast<float>(FMath::Fmod(FPlatformTime::Seconds(), 1000.0)) / 2.4f);
	Canvas.Ring(At, 13.0f + 16.0f * Beat, 1.4f, AHUIPalette::WithAlpha(Colour, Alpha * 0.5f * (1.0f - Beat)));
	Canvas.Diamond(At, 11.0f, Colour);
	if (bOff)
	{
		const FVector2f Side(-Direction.Y, Direction.X);
		const FVector2f Base = At + Direction * 20.0f;
		Canvas.Fill({Base + Direction * 8.0f, Base + Side * 6.0f, Base - Side * 6.0f}, Colour);
	}
	const float Under = bOff && Direction.Y > 0.5f ? -1.0f : 1.0f;
	Canvas.Text(DistanceText(Distance), At + FVector2f(0.0f, 26.0f * Under), 11.0f, AHUIPalette::WithAlpha(AHUIPalette::Bone, Alpha), FVector2f(0.5f, 0.5f));
	if (bObjectiveEndsLevel)
	{
		Canvas.Text(TEXT("LEVEL END"), At + FVector2f(0.0f, 42.0f * Under), 9.0f, Colour, FVector2f(0.5f, 0.5f));
	}
}
