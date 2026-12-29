#include "Gameplay/UI/AHFieldMapWidget.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Game/AHCombatPlayerController.h"
#include "Gameplay/Level/AHSceneryCollision.h"
#include "Gameplay/Map/AHTacticalMapSubsystem.h"
#include "Gameplay/UI/AHCombatHUD.h"
#include "Gameplay/UI/AHUIPalette.h"
#include "InputCoreTypes.h"

namespace
{
	const FLinearColor FriendlyTone = FLinearColor::FromSRGBColor(FColor(0x7F, 0xB8, 0xC8));
	const FLinearColor HostileTone = FLinearColor::FromSRGBColor(FColor(0xE0, 0x5A, 0x46));
	const FLinearColor MissionTone = FLinearColor::FromSRGBColor(FColor(0xE6, 0xA9, 0x5C));
	constexpr float ClosestScale = 0.42f;

	bool InPanel(const FVector2f& Point, const FVector2f& Min, const FVector2f& Max)
	{
		return Point.X > Min.X && Point.X < Max.X && Point.Y > Min.Y && Point.Y < Max.Y;
	}

	/** The part of a segment inside the panel. False when there is none. */
	bool ClipToPanel(FVector2f& From, FVector2f& To, const FVector2f& Min, const FVector2f& Max)
	{
		float Enter = 0.0f;
		float Leave = 1.0f;
		const FVector2f Along = To - From;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			if (FMath::IsNearlyZero(Along[Axis]))
			{
				if (From[Axis] < Min[Axis] || From[Axis] > Max[Axis]) return false;
				continue;
			}
			const float A = (Min[Axis] - From[Axis]) / Along[Axis];
			const float B = (Max[Axis] - From[Axis]) / Along[Axis];
			Enter = FMath::Max(Enter, FMath::Min(A, B));
			Leave = FMath::Min(Leave, FMath::Max(A, B));
		}
		if (Enter >= Leave) return false;
		const FVector2f Start = From;
		From = Start + Along * Enter;
		To = Start + Along * Leave;
		return true;
	}
}

UAHFieldMapWidget::UAHFieldMapWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

int32 UAHFieldMapWidget::GetLevel() const
{
	const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	return Chapter ? AHCampaignLevels::FindLevel(Chapter->GetStage()) : INDEX_NONE;
}

const UAHTacticalMapSubsystem* UAHFieldMapWidget::GetMap() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UAHTacticalMapSubsystem>() : nullptr;
}

void UAHFieldMapWidget::ZoomBy(float Factor, const FVector2f& Anchor)
{
	const FVector2D Ground = View.ToWorld(Anchor);
	View.Scale *= Factor;
	KeepInView();
	View.Centre += Ground - View.ToWorld(Anchor);
	KeepInView();
}

void UAHFieldMapWidget::KeepInView()
{
	const UAHTacticalMapSubsystem* Map = GetMap();
	const FVector2f Panel = PanelMax - PanelMin;
	if (!Map || Panel.X <= 0.0f)
	{
		return;
	}
	const FVector2D Size = Map->GetMapSize();
	const float Whole = static_cast<float>(FMath::Min(Panel.X / Size.X, Panel.Y / Size.Y));
	View.Scale = FMath::Clamp(View.Scale, Whole, ClosestScale);
	View.Origin = (PanelMin + PanelMax) * 0.5f;
	// The edge of the map stops at the edge of the panel. An axis that fits is centred.
	const FVector2D Half(Panel.X * 0.5 / View.Scale, Panel.Y * 0.5 / View.Scale);
	const FVector2D Min = Map->GetMapMin();
	View.Centre.X = Half.X * 2.0 >= Size.X ? Min.X + Size.X * 0.5 : FMath::Clamp(View.Centre.X, Min.X + Half.X, Min.X + Size.X - Half.X);
	View.Centre.Y = Half.Y * 2.0 >= Size.Y ? Min.Y + Size.Y * 0.5 : FMath::Clamp(View.Centre.Y, Min.Y + Half.Y, Min.Y + Size.Y - Half.Y);
}

void UAHFieldMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Opening = FMath::Min(1.0f, Opening + InDeltaTime * 7.0f);
	const FVector2f Screen(MyGeometry.GetLocalSize());
	PanelMin = FVector2f(86.0f, 128.0f);
	PanelMax = Screen - FVector2f(56.0f, 96.0f);
	if (!bPlaced && PanelMax.X > PanelMin.X)
	{
		const APawn* Pawn = GetOwningPlayerPawn();
		View.Centre = Pawn ? FVector2D(Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y) : FVector2D::ZeroVector;
		View.Scale = (PanelMax.X - PanelMin.X) / 13000.0f;
		bPlaced = true;
	}

	FVector2f Push = Stick;
	const auto Pressed = [this](const FKey& A, const FKey& B) { return Held.Contains(A) || Held.Contains(B) ? 1.0f : 0.0f; };
	Push.X += Pressed(EKeys::D, EKeys::Right) - Pressed(EKeys::A, EKeys::Left);
	Push.Y += Pressed(EKeys::S, EKeys::Down) - Pressed(EKeys::W, EKeys::Up);
	View.Centre += FVector2D(Push) * (900.0 * InDeltaTime / FMath::Max(View.Scale, 0.001f));
	const float Zoom = StickZoom + Pressed(EKeys::E, EKeys::Add) - Pressed(EKeys::Q, EKeys::Subtract);
	if (Zoom != 0.0f)
	{
		View.Scale *= FMath::Pow(2.6f, Zoom * InDeltaTime);
	}
	KeepInView();
}

int32 UAHFieldMapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UAHTacticalMapSubsystem* Map = GetMap();
	if (!Map || !Map->IsMapReady() || !bPlaced)
	{
		return Layer;
	}
	const FVector2f Screen(AllottedGeometry.GetLocalSize());
	FAHMapCanvas Canvas(AllottedGeometry, OutDrawElements, Layer, Opening, Map->GetFillBrush());
	Canvas.Box(FVector2f::ZeroVector, Screen, AHUIPalette::WithAlpha(AHUIPalette::Ink * 0.55f, 0.965f), 0.0f);

	const FVector2D WorldMax = Map->GetMapMin() + Map->GetMapSize();
	const FVector2f Min = FVector2f::Max(PanelMin, View.ToScreen(Map->GetMapMin()));
	const FVector2f Max = FVector2f::Min(PanelMax, View.ToScreen(WorldMax));
	Canvas.Picture(Map->GetMapBrush(), Map->GetMapMin(), Map->GetMapSize(), View,
		{Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y)}, FLinearColor(1.12f, 1.12f, 1.12f, 1.0f));
	PaintGrid(Canvas, *Map, Min, Max);
	PaintMission(Canvas, *Map, Min, Max);
	Canvas.Frame(Min, Max, 1.5f, AHUIPalette::WithAlpha(AHUIPalette::Cool, 0.65f));

	const AAHCombatHUD* HUD = GetOwningPlayer() ? Cast<AAHCombatHUD>(GetOwningPlayer()->GetHUD()) : nullptr;
	Canvas.Text(TEXT("FIELD MAP"), FVector2f(PanelMin.X, 34.0f), 28.0f, AHUIPalette::Bone, FVector2f(0.0f, 0.0f));
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	if (const int32 Level = GetLevel(); Levels.IsValidIndex(Level))
	{
		const FString Name = FString::Printf(TEXT("LEVEL %d OF %d  /  %s"), Level + 1, Levels.Num(), Levels[Level].Name);
		const FVector2f At(PanelMin.X + 2.0f, 78.0f);
		Canvas.Text(Name, At, 12.0f, MissionTone, FVector2f(0.0f, 0.0f));
		Canvas.Text(FString(TEXT("GOAL:  ")) + Levels[Level].Goal, At + FVector2f(FAHMapCanvas::Measure(Name, 12.0f).X + 24.0f, 0.0f), 12.0f, AHUIPalette::Bone, FVector2f(0.0f, 0.0f), false);
	}
	else
	{
		Canvas.Text(TEXT("EREBUS  /  FOR A WHILE"), FVector2f(PanelMin.X + 2.0f, 78.0f), 12.0f, AHUIPalette::Cool, FVector2f(0.0f, 0.0f), false);
	}
	const APawn* Pawn = GetOwningPlayerPawn();
	FVector Objective;
	if (HUD && Pawn && !HUD->GetCurrentObjective().IsEmpty())
	{
		FString Where = TEXT("OBJECTIVE");
		if (Map->FindObjective(Pawn, Objective))
		{
			Where = FString::Printf(TEXT("OBJECTIVE  /  %s  /  %d M"), *Map->GetGridReference(Objective),
				FMath::RoundToInt32(FVector::Dist2D(Pawn->GetActorLocation(), Objective) / 100.0));
		}
		Canvas.Text(Where, FVector2f(PanelMax.X, 40.0f), 12.0f, MissionTone, FVector2f(1.0f, 0.0f));
		Canvas.Text(HUD->GetCurrentObjective().ToString(), FVector2f(PanelMax.X, 62.0f), 18.0f, AHUIPalette::Bone, FVector2f(1.0f, 0.0f));
	}
	PaintLegend(Canvas, Screen);
	return Canvas.GetLayer();
}

void UAHFieldMapWidget::PaintGrid(FAHMapCanvas& Canvas, const UAHTacticalMapSubsystem& Map, const FVector2f& Min, const FVector2f& Max) const
{
	const FVector2D Start = Map.GetMapMin();
	const FVector2D Size = Map.GetMapSize();
	const float Square = UAHTacticalMapSubsystem::GridSpacing * View.Scale;
	const FLinearColor Rule = AHUIPalette::WithAlpha(AHUIPalette::Bone, 0.11f);
	for (int32 Column = 0; Column * UAHTacticalMapSubsystem::GridSpacing < Size.X; ++Column)
	{
		const float X = View.ToScreen(FVector2D(Start.X + Column * UAHTacticalMapSubsystem::GridSpacing, Start.Y)).X;
		if (Column > 0 && X > Min.X && X < Max.X) Canvas.Box(FVector2f(X - 0.6f, Min.Y), FVector2f(X + 0.6f, Max.Y), Rule);
		const float Label = X + Square * 0.5f;
		if (Label > Min.X && Label < Max.X) Canvas.Text(FString::FromInt(Column + 1), FVector2f(Label, Min.Y - 6.0f), 11.0f, AHUIPalette::Cool, FVector2f(0.5f, 1.0f));
	}
	for (int32 Row = 0; Row * UAHTacticalMapSubsystem::GridSpacing < Size.Y; ++Row)
	{
		const float Y = View.ToScreen(FVector2D(Start.X, Start.Y + Row * UAHTacticalMapSubsystem::GridSpacing)).Y;
		if (Row > 0 && Y > Min.Y && Y < Max.Y) Canvas.Box(FVector2f(Min.X, Y - 0.6f), FVector2f(Max.X, Y + 0.6f), Rule);
		const float Label = Y + Square * 0.5f;
		if (Label > Min.Y && Label < Max.Y) Canvas.Text(FString::Printf(TEXT("%c"), static_cast<TCHAR>(TEXT('A') + Row)), FVector2f(Min.X - 14.0f, Label), 11.0f, AHUIPalette::Cool, FVector2f(0.5f, 0.5f));
	}
}

void UAHFieldMapWidget::PaintMission(FAHMapCanvas& Canvas, const UAHTacticalMapSubsystem& Map, const FVector2f& Min, const FVector2f& Max) const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	const float Time = static_cast<float>(FMath::Fmod(FPlatformTime::Seconds(), 1000.0));
	const FVector Here = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	FVector Objective = FVector::ZeroVector;
	const bool bObjective = Pawn && Map.FindObjective(Pawn, Objective);

	const float NameSize = FMath::Clamp(View.Scale * 95.0f, 9.0f, 16.0f);
	for (const FAHMapPlace& Place : UAHTacticalMapSubsystem::GetPlaces())
	{
		const FVector2f At = View.ToScreen(Place.Location);
		if (InPanel(At, Min + FVector2f(70.0f, 12.0f), Max - FVector2f(70.0f, 12.0f)))
		{
			Canvas.Text(Place.Name, At, NameSize, AHUIPalette::WithAlpha(AHUIPalette::Bone, 0.88f), FVector2f(0.5f, 0.5f));
		}
	}

	if (bObjective)
	{
		// The way there follows the street, the ramp and the deck, not a straight line through walls.
		TArray<FVector2D> Way;
		Way.Add(FVector2D(Here.X, Here.Y));
		const bool bEast = Objective.X >= Here.X;
		const TConstArrayView<FVector> Route = AHSceneryCollision::GetRoute();
		for (int32 Step = 0; Step < Route.Num(); ++Step)
		{
			const FVector& Point = Route[bEast ? Step : Route.Num() - 1 - Step];
			if (bEast ? (Point.X > Here.X + 200.0 && Point.X < Objective.X - 200.0) : (Point.X < Here.X - 200.0 && Point.X > Objective.X + 200.0))
			{
				Way.Add(FVector2D(Point.X, Point.Y));
			}
		}
		Way.Add(FVector2D(Objective.X, Objective.Y));
		for (int32 Index = 1; Index < Way.Num(); ++Index)
		{
			FVector2f From = View.ToScreen(Way[Index - 1]);
			FVector2f To = View.ToScreen(Way[Index]);
			if (ClipToPanel(From, To, Min, Max))
			{
				Canvas.Dashes(From, To, 5.0f, 12.0f, 9.0f, Time * 22.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.45f));
				Canvas.Dashes(From, To, 2.6f, 12.0f, 9.0f, Time * 22.0f, AHUIPalette::WithAlpha(MissionTone, 0.85f));
			}
		}
	}

	if (const int32 Level = GetLevel(); Level != INDEX_NONE)
	{
		// Where this level began and where it ends.
		const auto Label = [&Canvas](const TCHAR* Name, const FVector2f& At)
		{
			const FVector2f Size = FAHMapCanvas::Measure(Name, 10.0f);
			Canvas.Box(At - FVector2f(5.0f, Size.Y * 0.5f + 2.0f), At + FVector2f(Size.X + 5.0f, Size.Y * 0.5f + 2.0f), AHUIPalette::WithAlpha(AHUIPalette::Ink, 0.72f), 2.0f);
			Canvas.Text(Name, At, 10.0f, AHUIPalette::Bone, FVector2f(0.0f, 0.5f));
		};
		const FVector2f Start = View.ToScreen(AHCampaignLevels::GetStart(Level));
		if (InPanel(Start, Min, Max - FVector2f(110.0f, 0.0f)))
		{
			Canvas.Ring(Start, 8.0f, 2.4f, AHUIPalette::Bone);
			Label(TEXT("LEVEL START"), Start + FVector2f(18.0f, 20.0f));
		}
		const FVector2f End = View.ToScreen(AHCampaignLevels::GetEnd(Level));
		if (InPanel(End, Min + FVector2f(0.0f, 34.0f), Max - FVector2f(110.0f, 0.0f)))
		{
			Canvas.Flag(End, 32.0f, AHUIPalette::Bone);
			Label(TEXT("LEVEL END"), End + FVector2f(34.0f, -24.0f));
		}
	}

	for (const FAHMapContact& Contact : Map.GetContacts())
	{
		const FVector2f At = View.ToScreen(Contact.Location);
		if (!InPanel(At, Min, Max)) continue;
		if (Contact.Type == EAHMapContact::Hostile)
		{
			Canvas.Disc(At, 8.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Contact.Certainty));
			Canvas.Disc(At, 5.6f, AHUIPalette::WithAlpha(HostileTone, Contact.Certainty));
		}
		else
		{
			Canvas.Arrow(At, View.Direction(Contact.Yaw), Contact.Type == EAHMapContact::Vehicle ? 13.0f : 9.0f, FriendlyTone);
		}
	}

	if (bObjective)
	{
		const FVector2f At = View.ToScreen(Objective);
		if (InPanel(At, Min, Max))
		{
			const float Beat = FMath::Frac(Time / 2.0f);
			Canvas.Ring(At, 14.0f + 22.0f * Beat, 1.8f, AHUIPalette::WithAlpha(MissionTone, 0.7f * (1.0f - Beat)));
			Canvas.Diamond(At, 12.0f, MissionTone);
		}
	}
	if (Pawn)
	{
		const FVector2f At = View.ToScreen(Here);
		if (InPanel(At, Min, Max))
		{
			const float Yaw = static_cast<float>(GetOwningPlayer()->GetControlRotation().Yaw);
			const float Centre = FMath::DegreesToRadians(Yaw - View.UpYaw);
			for (int32 Slice = 0; Slice < 8; ++Slice)
			{
				const float From = Centre + FMath::DegreesToRadians(-42.0f + Slice * 10.5f);
				const float To = From + FMath::DegreesToRadians(10.5f);
				Canvas.Shade({At, At + FVector2f(FMath::Sin(From), -FMath::Cos(From)) * 90.0f, At + FVector2f(FMath::Sin(To), -FMath::Cos(To)) * 90.0f},
					{FLinearColor(1.0f, 1.0f, 1.0f, 0.30f), FLinearColor(1.0f, 1.0f, 1.0f, 0.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.0f)});
			}
			Canvas.Arrow(At, View.Direction(Yaw), 14.0f, FLinearColor::White);
		}
	}
}

void UAHFieldMapWidget::PaintLegend(FAHMapCanvas& Canvas, const FVector2f& Screen) const
{
	const float Y = Screen.Y - 50.0f;
	float X = PanelMin.X + 10.0f;
	const FVector2f Up(0.0f, -1.0f);
	const auto Entry = [&Canvas, &X, Y](const TCHAR* Name, TFunctionRef<void(const FVector2f&)> Icon)
	{
		Icon(FVector2f(X, Y));
		Canvas.Text(Name, FVector2f(X + 18.0f, Y), 11.0f, AHUIPalette::Bone, FVector2f(0.0f, 0.5f), false);
		X += 18.0f + FAHMapCanvas::Measure(Name, 11.0f, false).X + 34.0f;
	};
	Entry(TEXT("YOU"), [&Canvas, &Up](const FVector2f& At) { Canvas.Arrow(At, Up, 10.0f, FLinearColor::White); });
	Entry(TEXT("FRIENDLY"), [&Canvas, &Up](const FVector2f& At) { Canvas.Arrow(At, Up, 8.0f, FriendlyTone); });
	Entry(TEXT("SPOTTED ENEMY"), [&Canvas](const FVector2f& At) { Canvas.Disc(At, 5.6f, HostileTone); });
	Entry(TEXT("OBJECTIVE"), [&Canvas](const FVector2f& At) { Canvas.Diamond(At, 8.0f, MissionTone); });
	Entry(TEXT("LEVEL START"), [&Canvas](const FVector2f& At) { Canvas.Ring(At, 6.0f, 2.0f, AHUIPalette::Bone); });
	Entry(TEXT("LEVEL END"), [&Canvas](const FVector2f& At) { Canvas.Flag(At + FVector2f(-3.0f, 9.0f), 18.0f, AHUIPalette::Bone); });
	Canvas.Text(TEXT("WHEEL  ZOOM      DRAG  MOVE      M  CLOSE"), FVector2f(PanelMax.X, Y), 11.0f, AHUIPalette::Cool, FVector2f(1.0f, 0.5f), false);
}

FReply UAHFieldMapWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::M || Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Left || Key == EKeys::Gamepad_FaceButton_Right)
	{
		// The press that opened the map can repeat into it while the key is still down, and one that
		// closed it would repeat into the game and open it again. So the map closes on the release.
		if (!InKeyEvent.IsRepeat())
		{
			ClosingKey = Key;
		}
		return FReply::Handled();
	}
	Held.Add(Key);
	return FReply::Handled();
}

FReply UAHFieldMapWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	Held.Remove(Key);
	if (ClosingKey.IsValid() && Key == ClosingKey)
	{
		ClosingKey = EKeys::Invalid;
		if (AAHCombatPlayerController* Controller = Cast<AAHCombatPlayerController>(GetOwningPlayer()))
		{
			Controller->CloseFieldMap();
		}
	}
	return FReply::Handled();
}

FReply UAHFieldMapWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey Key = InAnalogEvent.GetKey();
	const float Value = FMath::Abs(InAnalogEvent.GetAnalogValue()) < 0.2f ? 0.0f : InAnalogEvent.GetAnalogValue();
	if (Key == EKeys::Gamepad_LeftX) Stick.X = Value;
	else if (Key == EKeys::Gamepad_LeftY) Stick.Y = -Value;
	else if (Key == EKeys::Gamepad_RightY) StickZoom = Value;
	else return FReply::Unhandled();
	return FReply::Handled();
}

FReply UAHFieldMapWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	ZoomBy(FMath::Pow(1.22f, InMouseEvent.GetWheelDelta()), FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())));
	return FReply::Handled();
}

FReply UAHFieldMapWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	bDragging = true;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UAHFieldMapWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UAHFieldMapWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDragging)
	{
		return FReply::Unhandled();
	}
	const FVector2f Now(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
	const FVector2f Before(InGeometry.AbsoluteToLocal(InMouseEvent.GetLastScreenSpacePosition()));
	View.Centre -= FVector2D(Now - Before) / FMath::Max(View.Scale, 0.001f);
	KeepInView();
	return FReply::Handled();
}
