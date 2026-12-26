#include "Gameplay/Map/AHMapCanvas.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

FVector2f FAHMapView::ToScreen(const FVector2D& World) const
{
	const double Angle = FMath::DegreesToRadians(static_cast<double>(UpYaw));
	const FVector2D Forward(FMath::Cos(Angle), FMath::Sin(Angle));
	const FVector2D Right(-Forward.Y, Forward.X);
	const FVector2D Offset = World - Centre;
	return Origin + FVector2f(static_cast<float>(Offset | Right), -static_cast<float>(Offset | Forward)) * Scale;
}

FVector2D FAHMapView::ToWorld(const FVector2f& Screen) const
{
	const double Angle = FMath::DegreesToRadians(static_cast<double>(UpYaw));
	const FVector2D Forward(FMath::Cos(Angle), FMath::Sin(Angle));
	const FVector2D Right(-Forward.Y, Forward.X);
	const FVector2f Offset = (Screen - Origin) / FMath::Max(Scale, UE_SMALL_NUMBER);
	return Centre + Right * Offset.X - Forward * Offset.Y;
}

FVector2f FAHMapView::Direction(float Yaw) const
{
	const float Angle = FMath::DegreesToRadians(Yaw - UpYaw);
	return FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle));
}

FAHMapCanvas::FAHMapCanvas(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, float InOpacity, const FSlateBrush& InFill)
	: Geometry(InGeometry), Elements(InElements), Layer(InLayer), Opacity(InOpacity), FillBrush(InFill)
{
}

FColor FAHMapCanvas::Pack(const FLinearColor& Color) const
{
	return FLinearColor(Color.R, Color.G, Color.B, FMath::Clamp(Color.A * Opacity, 0.0f, 1.0f)).ToFColor(true);
}

void FAHMapCanvas::Submit(const FSlateBrush& Brush, TArray<FSlateVertex>&& Vertices, TArray<SlateIndex>&& Indices)
{
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush);
	if (Handle.IsValid() && Indices.Num() > 0)
	{
		FSlateDrawElement::MakeCustomVerts(Elements, ++Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	}
}

void FAHMapCanvas::Fill(TConstArrayView<FVector2f> Outline, const FLinearColor& Color, float Feather)
{
	const int32 Count = Outline.Num();
	if (Count < 3 || Color.A <= 0.0f)
	{
		return;
	}
	FVector2f Middle = FVector2f::ZeroVector;
	for (const FVector2f& Point : Outline) Middle += Point / static_cast<float>(Count);

	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor Solid = Pack(Color);
	const FColor Clear(Solid.R, Solid.G, Solid.B, 0);
	const FVector2f UV(0.5f, 0.5f);
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	Vertices.Reserve(Count * 2);
	Indices.Reserve(Count * 9);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2f& Point = Outline[Index];
		const FVector2f In = (Point - Outline[(Index + Count - 1) % Count]).GetSafeNormal();
		const FVector2f Out = (Outline[(Index + 1) % Count] - Point).GetSafeNormal();
		FVector2f Normal(In.Y + Out.Y, -In.X - Out.X);
		Normal = Normal.GetSafeNormal();
		if ((Normal | (Point - Middle)) < 0.0f) Normal *= -1.0f;
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point - Normal * Feather * 0.5f, UV, Solid));
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point + Normal * Feather * 0.5f, UV, Clear));
	}
	for (int32 Index = 2; Index < Count; ++Index)
	{
		Indices.Append({0, static_cast<SlateIndex>((Index - 1) * 2), static_cast<SlateIndex>(Index * 2)});
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const SlateIndex A = static_cast<SlateIndex>(Index * 2);
		const SlateIndex B = static_cast<SlateIndex>(((Index + 1) % Count) * 2);
		Indices.Append({A, static_cast<SlateIndex>(A + 1), B, B, static_cast<SlateIndex>(A + 1), static_cast<SlateIndex>(B + 1)});
	}
	Submit(FillBrush, MoveTemp(Vertices), MoveTemp(Indices));
}

void FAHMapCanvas::Shade(TConstArrayView<FVector2f> Outline, TConstArrayView<FLinearColor> Colors)
{
	if (Outline.Num() < 3 || Colors.Num() != Outline.Num())
	{
		return;
	}
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	for (int32 Index = 0; Index < Outline.Num(); ++Index)
	{
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Outline[Index], FVector2f(0.5f, 0.5f), Pack(Colors[Index])));
		if (Index >= 2) Indices.Append({0, static_cast<SlateIndex>(Index - 1), static_cast<SlateIndex>(Index)});
	}
	Submit(FillBrush, MoveTemp(Vertices), MoveTemp(Indices));
}

void FAHMapCanvas::Picture(const FSlateBrush& Map, const FVector2D& MapMin, const FVector2D& MapSize, const FAHMapView& View,
	TConstArrayView<FVector2f> Outline, const FLinearColor& Tint)
{
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor Color = Pack(Tint);
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	for (int32 Index = 0; Index < Outline.Num(); ++Index)
	{
		const FVector2D UV = (View.ToWorld(Outline[Index]) - MapMin) / MapSize;
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Outline[Index], FVector2f(UV), Color));
		if (Index >= 2) Indices.Append({0, static_cast<SlateIndex>(Index - 1), static_cast<SlateIndex>(Index)});
	}
	Submit(Map, MoveTemp(Vertices), MoveTemp(Indices));
}

void FAHMapCanvas::Box(const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color, float Feather)
{
	Fill({Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y)}, Color, Feather);
}

void FAHMapCanvas::Frame(const FVector2f& Min, const FVector2f& Max, float Thickness, const FLinearColor& Color)
{
	Box(Min, FVector2f(Max.X, Min.Y + Thickness), Color);
	Box(FVector2f(Min.X, Max.Y - Thickness), Max, Color);
	Box(FVector2f(Min.X, Min.Y + Thickness), FVector2f(Min.X + Thickness, Max.Y - Thickness), Color);
	Box(FVector2f(Max.X - Thickness, Min.Y + Thickness), FVector2f(Max.X, Max.Y - Thickness), Color);
}

void FAHMapCanvas::Line(const FVector2f& From, const FVector2f& To, float Thickness, const FLinearColor& Color)
{
	const FVector2f Along = (To - From).GetSafeNormal();
	const FVector2f Side = FVector2f(-Along.Y, Along.X) * Thickness * 0.5f;
	Fill({From + Side, To + Side, To - Side, From - Side}, Color);
}

void FAHMapCanvas::Dashes(const FVector2f& From, const FVector2f& To, float Thickness, float Dash, float Gap, float Phase, const FLinearColor& Color)
{
	const float Length = (To - From).Size();
	const FVector2f Along = (To - From).GetSafeNormal();
	const float Period = FMath::Max(1.0f, Dash + Gap);
	for (float At = FMath::Fmod(Phase, Period) - Period; At < Length; At += Period)
	{
		const float Start = FMath::Max(0.0f, At);
		const float End = FMath::Min(Length, At + Dash);
		if (End > Start + 0.5f) Line(From + Along * Start, From + Along * End, Thickness, Color);
	}
}

void FAHMapCanvas::Disc(const FVector2f& Centre, float Radius, const FLinearColor& Color)
{
	TArray<FVector2f, TInlineAllocator<24>> Outline;
	for (int32 Index = 0; Index < 24; ++Index)
	{
		const float Angle = UE_TWO_PI * Index / 24.0f;
		Outline.Add(Centre + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
	}
	Fill(Outline, Color);
}

void FAHMapCanvas::Ring(const FVector2f& Centre, float Radius, float Thickness, const FLinearColor& Color)
{
	constexpr int32 Segments = 32;
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor Solid = Pack(Color);
	const FColor Clear(Solid.R, Solid.G, Solid.B, 0);
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = UE_TWO_PI * Index / Segments;
		const FVector2f Spoke(FMath::Cos(Angle), FMath::Sin(Angle));
		const float Radii[] = {Radius - Thickness, Radius - Thickness * 0.4f, Radius + Thickness * 0.4f, Radius + Thickness};
		for (int32 Edge = 0; Edge < 4; ++Edge)
		{
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Centre + Spoke * FMath::Max(0.0f, Radii[Edge]),
				FVector2f(0.5f, 0.5f), Edge == 1 || Edge == 2 ? Solid : Clear));
		}
		const int32 Next = (Index + 1) % Segments;
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			const SlateIndex A = static_cast<SlateIndex>(Index * 4 + Edge);
			const SlateIndex B = static_cast<SlateIndex>(Next * 4 + Edge);
			Indices.Append({A, static_cast<SlateIndex>(A + 1), B, B, static_cast<SlateIndex>(A + 1), static_cast<SlateIndex>(B + 1)});
		}
	}
	Submit(FillBrush, MoveTemp(Vertices), MoveTemp(Indices));
}

void FAHMapCanvas::Diamond(const FVector2f& Centre, float Radius, const FLinearColor& Color)
{
	const auto Draw = [this, &Centre](float Reach, const FLinearColor& Tone)
	{
		Fill({Centre + FVector2f(0.0f, -Reach), Centre + FVector2f(Reach, 0.0f), Centre + FVector2f(0.0f, Reach), Centre + FVector2f(-Reach, 0.0f)}, Tone);
	};
	Draw(Radius + 2.5f, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Color.A));
	Draw(Radius, Color);
	Draw(Radius * 0.42f, FLinearColor(0.0f, 0.0f, 0.0f, 0.60f * Color.A));
}

void FAHMapCanvas::Flag(const FVector2f& Foot, float Height, const FLinearColor& Color)
{
	const auto Draw = [this, &Foot, Height](float Rim, const FLinearColor& Tone)
	{
		const FVector2f Top = Foot - FVector2f(0.0f, Height);
		Fill({Foot + FVector2f(-1.2f - Rim, Rim), Top + FVector2f(-1.2f - Rim, -Rim), Top + FVector2f(1.2f + Rim, -Rim), Foot + FVector2f(1.2f + Rim, Rim)}, Tone);
		Fill({Top + FVector2f(1.2f, -Rim), Top + FVector2f(1.2f + Height * 0.72f + Rim * 2.0f, Height * 0.27f), Top + FVector2f(1.2f, Height * 0.54f + Rim)}, Tone);
	};
	Draw(2.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Color.A));
	Draw(0.0f, Color);
}

void FAHMapCanvas::Head(const FVector2f& Centre, const FVector2f& Direction, float Radius, const FLinearColor& Color)
{
	const FVector2f Side(-Direction.Y, Direction.X);
	const FVector2f Tip = Centre + Direction * Radius;
	const FVector2f Notch = Centre - Direction * Radius * 0.42f;
	const FVector2f Left = Centre - Direction * Radius * 0.86f - Side * Radius * 0.74f;
	const FVector2f Right = Centre - Direction * Radius * 0.86f + Side * Radius * 0.74f;
	// Two halves that meet on the middle line, because the notch makes the whole shape concave.
	Fill({Tip, Notch, Left}, Color, 0.8f);
	Fill({Tip, Right, Notch}, Color, 0.8f);
}

void FAHMapCanvas::Arrow(const FVector2f& Centre, const FVector2f& Direction, float Radius, const FLinearColor& Color)
{
	Head(Centre - Direction * 0.4f, Direction, Radius + 3.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.80f * Color.A));
	Head(Centre, Direction, Radius, Color);
}

FVector2f FAHMapCanvas::Measure(const FString& Value, float Size, bool bBold)
{
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font));
}

void FAHMapCanvas::Text(const FString& Value, const FVector2f& Position, float Size, const FLinearColor& Color, const FVector2f& Align, bool bBold)
{
	FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	const FVector2f Extent = FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font));
	Font.OutlineSettings = FFontOutlineSettings(1, FLinearColor(0.0f, 0.0f, 0.0f, 0.70f * Color.A * Opacity));
	FSlateDrawElement::MakeText(Elements, ++Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position - Extent * Align)),
		Value, Font, ESlateDrawEffect::None, FLinearColor(Color.R, Color.G, Color.B, Color.A * Opacity));
}
