#include "Gameplay/Story/AHStoryShapes.h"

namespace AHStoryArt
{
	FLinearColor StoryTone(uint8 R, uint8 G, uint8 B, float Alpha)
	{
		FLinearColor Color = FLinearColor::FromSRGBColor(FColor(R, G, B));
		Color.A = Alpha;
		return Color;
	}

	FLinearColor Faded(FLinearColor Color, float Alpha)
	{
		Color.A *= Alpha;
		return Color;
	}

	FLinearColor Blend(const FLinearColor& A, const FLinearColor& B, float Alpha)
	{
		return FLinearColor(FMath::Lerp(A.R, B.R, Alpha), FMath::Lerp(A.G, B.G, Alpha), FMath::Lerp(A.B, B.B, Alpha), FMath::Lerp(A.A, B.A, Alpha));
	}

	float Rise(float From, float To, float Value)
	{
		const float X = FMath::Clamp((Value - From) / FMath::Max(0.0001f, To - From), 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}

	float Chance(int32 Seed)
	{
		uint32 X = static_cast<uint32>(Seed) * 747796405u + 2891336453u;
		X = ((X >> ((X >> 28u) + 4u)) ^ X) * 277803737u;
		X = (X >> 22u) ^ X;
		return static_cast<float>(X & 0xFFFFFFu) / 16777215.0f;
	}

	static float Lattice(int32 X, int32 Y, int32 Z)
	{
		return Chance(X * 73 + Y * 7919 + Z * 104729);
	}

	float SmoothNoise(const FVector3f& P)
	{
		const float FX = FMath::FloorToFloat(P.X);
		const float FY = FMath::FloorToFloat(P.Y);
		const float FZ = FMath::FloorToFloat(P.Z);
		const int32 X = static_cast<int32>(FX);
		const int32 Y = static_cast<int32>(FY);
		const int32 Z = static_cast<int32>(FZ);
		const float U = Rise(0.0f, 1.0f, P.X - FX);
		const float V = Rise(0.0f, 1.0f, P.Y - FY);
		const float W = Rise(0.0f, 1.0f, P.Z - FZ);
		const float Near = FMath::Lerp(FMath::Lerp(Lattice(X, Y, Z), Lattice(X + 1, Y, Z), U), FMath::Lerp(Lattice(X, Y + 1, Z), Lattice(X + 1, Y + 1, Z), U), V);
		const float Far = FMath::Lerp(FMath::Lerp(Lattice(X, Y, Z + 1), Lattice(X + 1, Y, Z + 1), U), FMath::Lerp(Lattice(X, Y + 1, Z + 1), Lattice(X + 1, Y + 1, Z + 1), U), V);
		return FMath::Lerp(Near, Far, W);
	}

	float Rugged(const FVector3f& P)
	{
		return SmoothNoise(P) * 0.52f + SmoothNoise(P * 2.1f) * 0.27f + SmoothNoise(P * 4.3f) * 0.14f + SmoothNoise(P * 8.7f) * 0.07f;
	}

	void PaintStars(FAHStoryFrame& Frame, float Time, int32 Count, float Bottom, float Drift)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Depth = 0.3f + 0.7f * Chance(Index * 5 + 3);
			const float X = FMath::Frac(Chance(Index * 5) + Time * Drift * Depth) * Frame.Size.X;
			const float Y = Chance(Index * 5 + 1) * Bottom;
			const float Twinkle = 0.72f + 0.28f * FMath::Sin(Time * (0.8f + 2.0f * Chance(Index * 5 + 4)) + static_cast<float>(Index));
			const float Bright = FMath::Pow(Chance(Index * 5 + 2), 3.0f);
			const float Reach = (0.7f + 1.3f * Bright) * Frame.Size.Y / 1080.0f;
			const FLinearColor Color = StoryTone(0xDC, 0xE4, 0xE8, (0.22f + 0.78f * Bright) * Twinkle);
			const FVector2f At(X, Y);
			Frame.Box(At - FVector2f(Reach, Reach), At + FVector2f(Reach, Reach), Color);
			if (Bright > 0.72f)
			{
				Frame.Glow(At, Reach * 6.0f, Faded(Color, 0.30f));
			}
		}
	}

	/** A closed smooth curve through the given points. */
	static void Smooth(TConstArrayView<FVector2f> Points, int32 Steps, TArray<FVector2f>& Out)
	{
		Out.Reset();
		const int32 Count = Points.Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2f P0 = Points[(Index + Count - 1) % Count];
			const FVector2f P1 = Points[Index];
			const FVector2f P2 = Points[(Index + 1) % Count];
			const FVector2f P3 = Points[(Index + 2) % Count];
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const float T = static_cast<float>(Step) / static_cast<float>(Steps);
				const float T2 = T * T;
				const float T3 = T2 * T;
				Out.Add((P1 * 2.0f + (P2 - P0) * T + (P0 * 2.0f - P1 * 5.0f + P2 * 4.0f - P3) * T2 + (P1 * 3.0f - P0 - P2 * 3.0f + P3) * T3) * 0.5f);
			}
		}
	}

	void PaintBody(FAHStoryFrame& Frame, const FStoryBody& Body, TConstArrayView<FVector2f> Shape, const FVector2f& Middle, bool bSmooth)
	{
		TArray<FVector2f> Outline;
		if (bSmooth)
		{
			Smooth(Shape, 6, Outline);
		}
		else
		{
			for (const FVector2f& Point : Shape) Outline.Add(Point);
		}
		const int32 Count = Outline.Num();
		float Low = Outline[0].Y;
		float High = Outline[0].Y;
		for (const FVector2f& Point : Outline)
		{
			Low = FMath::Min(Low, Point.Y);
			High = FMath::Max(High, Point.Y);
		}
		const auto ToScreen = [&Body](const FVector2f& Point) { return Body.Origin + Point * Body.Scale; };
		const auto Shade = [&Body, Low, High](const FVector2f& Point) { return Blend(Body.Top, Body.Bottom, (Point.Y - Low) / FMath::Max(0.001f, High - Low)); };

		const uint32 First = static_cast<uint32>(Frame.Vertices.Num());
		Frame.Vertices.Add({ToScreen(Middle), Shade(Middle)});
		for (const FVector2f& Point : Outline) Frame.Vertices.Add({ToScreen(Point), Shade(Point)});
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Frame.Indices.Add(First);
			Frame.Indices.Add(First + 1 + static_cast<uint32>(Index));
			Frame.Indices.Add(First + 1 + static_cast<uint32>((Index + 1) % Count));
		}
		const FVector2f Light = Body.Light.GetSafeNormal();
		const float Soft = 1.2f / Body.Scale;
		TArray<FVector2f> Normals;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2f Along = Outline[(Index + 1) % Count] - Outline[(Index + Count - 1) % Count];
			FVector2f Normal = FVector2f(Along.Y, -Along.X).GetSafeNormal();
			if ((Normal | (Outline[Index] - Middle)) < 0.0f) Normal = Normal * -1.0f;
			Normals.Add(Normal);
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Next = (Index + 1) % Count;
			const FVector2f A = Outline[Index];
			const FVector2f B = Outline[Next];
			const float LitA = FMath::Pow(FMath::Clamp(Normals[Index] | Light, 0.0f, 1.0f), 1.6f);
			const float LitB = FMath::Pow(FMath::Clamp(Normals[Next] | Light, 0.0f, 1.0f), 1.6f);
			const FLinearColor EdgeA = Blend(Shade(A), Body.RimColor, LitA * Body.RimColor.A);
			const FLinearColor EdgeB = Blend(Shade(B), Body.RimColor, LitB * Body.RimColor.A);
			FLinearColor RimA = Body.RimColor;
			FLinearColor RimB = Body.RimColor;
			RimA.A *= LitA;
			RimB.A *= LitB;
			const FVector2f InA = A - Normals[Index] * Body.RimWidth;
			const FVector2f InB = B - Normals[Next] * Body.RimWidth;
			Frame.Quad(ToScreen(A), ToScreen(B), ToScreen(InB), ToScreen(InA), RimA, RimB, Faded(RimB, 0.0f), Faded(RimA, 0.0f));
			FLinearColor OutA = EdgeA;
			FLinearColor OutB = EdgeB;
			OutA.A = 1.0f;
			OutB.A = 1.0f;
			Frame.Quad(ToScreen(A), ToScreen(B), ToScreen(B + Normals[Next] * Soft), ToScreen(A + Normals[Index] * Soft), OutA, OutB, Faded(OutB, 0.0f), Faded(OutA, 0.0f));
		}
	}

	void PaintShip(FAHStoryFrame& Frame, const FVector2f& At, float Length, const FLinearColor& Hull, const FLinearColor& Edge, float Burn, float Alpha)
	{
		const auto P = [&At, Length](float X, float Y) { return At + FVector2f(X, Y) * Length; };
		const FLinearColor Dark = Faded(Blend(Hull, StoryBlack, 0.55f), Alpha);
		const FLinearColor Lit = Faded(Hull, Alpha);
		Frame.Glow(P(0.53f, 0.005f), Length * 0.16f, Faded(Signal(), 0.55f * Burn * Alpha), 0.45f);
		// Hull: a long wedge with a step under the bridge.
		Frame.Quad(P(-0.50f, 0.005f), P(-0.16f, -0.040f), P(0.50f, -0.034f), P(0.50f, 0.010f), Lit, Lit, Lit, Dark);
		Frame.Quad(P(-0.50f, 0.005f), P(0.50f, 0.010f), P(0.46f, 0.050f), P(-0.10f, 0.044f), Lit, Dark, Dark, Dark);
		Frame.Quad(P(0.08f, -0.036f), P(0.13f, -0.082f), P(0.34f, -0.082f), P(0.40f, -0.035f), Lit, Lit, Lit, Dark);
		Frame.Quad(P(0.17f, -0.082f), P(0.19f, -0.112f), P(0.27f, -0.112f), P(0.29f, -0.082f), Lit, Lit, Lit, Dark);
		Frame.Line(P(0.225f, -0.112f), P(0.225f, -0.165f), Length * 0.004f + 0.6f, Lit);
		Frame.Quad(P(0.14f, 0.046f), P(0.36f, 0.049f), P(0.33f, 0.074f), P(0.18f, 0.072f), Dark);
		const FLinearColor Rim = Faded(Edge, Alpha);
		const float Thin = FMath::Max(0.8f, Length * 0.0035f);
		Frame.Line(P(-0.50f, 0.004f), P(-0.16f, -0.040f), Thin, Faded(Rim, 0.6f), Rim);
		Frame.Line(P(-0.16f, -0.040f), P(0.08f, -0.038f), Thin, Rim);
		Frame.Line(P(0.13f, -0.082f), P(0.34f, -0.082f), Thin, Rim);
		Frame.Box(P(0.50f, -0.026f), P(0.512f, 0.004f), Faded(StoryTone(0xD8, 0xF0, 0xF6), Burn * Alpha));
		for (int32 Window = 0; Window < 9; ++Window)
		{
			if (Chance(Window + 91) < 0.3f) continue;
			const FVector2f Spot = P(-0.14f + 0.065f * static_cast<float>(Window), -0.012f);
			Frame.Box(Spot, Spot + FVector2f(Length * 0.012f, FMath::Max(1.0f, Length * 0.004f)), Faded(Amber(), 0.8f * Alpha));
		}
	}

	void PaintSkyline(FAHStoryFrame& Frame, float Ground, float Height, float Offset, int32 Seed, const FLinearColor& Tower, const FLinearColor& Foot, float LitWindows)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		float X = -160.0f * Unit + Offset;
		for (int32 Index = 0; X < Frame.Size.X + 40.0f * Unit; ++Index)
		{
			const float Width = (46.0f + 84.0f * Chance(Seed + Index * 4)) * Unit;
			const float Tall = Height * (0.35f + 0.65f * FMath::Pow(Chance(Seed + Index * 4 + 1), 1.5f));
			const float Break = (Chance(Seed + Index * 4 + 2) - 0.5f) * 0.32f * Tall;
			const FVector2f TopLeft(X, Ground - Tall - FMath::Max(0.0f, Break));
			const FVector2f TopRight(X + Width, Ground - Tall + FMath::Min(0.0f, Break));
			Frame.Quad(TopLeft, TopRight, FVector2f(X + Width, Ground), FVector2f(X, Ground), Tower, Tower, Foot, Foot);
			for (int32 Window = 0; Window < 10; ++Window)
			{
				if (Chance(Seed * 3 + Index * 31 + Window) > LitWindows) continue;
				const FVector2f Spot(X + Width * (0.15f + 0.7f * Chance(Seed + Index * 17 + Window * 3)), Ground - Tall * (0.12f + 0.68f * Chance(Seed + Index * 13 + Window * 5)));
				Frame.Box(Spot, Spot + FVector2f(3.0f, 5.0f) * Unit, Amber(0.55f));
			}
			X += Width + (6.0f + 26.0f * Chance(Seed + Index * 4 + 3)) * Unit;
		}
	}

	void PaintAsh(FAHStoryFrame& Frame, float Time, int32 Count, const FLinearColor& Color)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Near = 0.3f + 0.7f * Chance(Index * 7 + 11);
			const float X = FMath::Frac(Chance(Index * 7) + Time * 0.018f * Near + 0.012f * FMath::Sin(Time * 0.7f + static_cast<float>(Index)));
			const float Y = FMath::Frac(Chance(Index * 7 + 1) - Time * 0.030f * Near);
			const FVector2f At(X * Frame.Size.X, Y * Frame.Size.Y);
			const float Reach = (0.8f + 2.2f * Near * Near) * Unit;
			const float Flicker = 0.55f + 0.45f * FMath::Sin(Time * (1.4f + 2.0f * Near) + static_cast<float>(Index) * 1.7f);
			Frame.Quad(At + FVector2f(0.0f, -Reach), At + FVector2f(Reach * 0.8f, 0.0f), At + FVector2f(0.0f, Reach), At + FVector2f(-Reach * 0.8f, 0.0f), Faded(Color, Flicker * Near));
		}
	}

	void PaintColony(FAHStoryFrame& Frame, float Local, float Burnt)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x05, 0x07, 0x0A), StoryTone(0x0B, 0x10, 0x15));
		PaintStars(Frame, Local, 260, Frame.Size.Y, 0.0012f);

		const float Push = 1.0f + 0.05f * Rise(0.0f, 10.0f, Local);
		const FVector2f Centre(Frame.Size.X * 0.64f, Frame.Size.Y * 1.30f);
		const float Radius = Frame.Size.Y * 0.98f * Push;
		const FVector3f Sun = FVector3f(0.86f, 0.40f, -0.20f).GetSafeNormal();

		// The sun is just behind the limb.
		const FVector2f Dawn = Centre + FVector2f(0.86f, -0.51f) * Radius;
		Frame.Glow(Dawn, Radius * 0.62f, StoryTone(0xC9, 0x9A, 0x62, 0.32f));

		constexpr int32 Rings = 58;
		constexpr int32 Spokes = 150;
		constexpr float FromAngle = 1.02f * 3.14159265f;
		constexpr float ToAngle = 2.0f * 3.14159265f;
		const float Spin = 0.55f + Local * 0.0075f;
		const float SpinSin = FMath::Sin(Spin);
		const float SpinCos = FMath::Cos(Spin);

		// Air above the ground.
		for (int32 Spoke = 0; Spoke < Spokes; ++Spoke)
		{
			const auto Edge = [&](int32 Index, FVector2f& Direction, float& Lit)
			{
				const float Angle = FMath::Lerp(FromAngle, ToAngle, static_cast<float>(Index) / static_cast<float>(Spokes));
				Direction = FVector2f(FMath::Cos(Angle), FMath::Sin(Angle));
				Lit = Rise(-0.55f, 0.95f, Direction.X * Sun.X - Direction.Y * Sun.Y);
			};
			FVector2f DirA;
			FVector2f DirB;
			float LitA = 0.0f;
			float LitB = 0.0f;
			Edge(Spoke, DirA, LitA);
			Edge(Spoke + 1, DirB, LitB);
			// The air takes the colour of the fire under it.
			const float Fire = Rise(0.4f, 1.9f, Burnt);
			const auto Air = [Fire](float Lit, float Alpha) { return Faded(Blend(Blend(StoryTone(0x4E, 0x74, 0x88), StoryTone(0xF0, 0xCF, 0x9C), Lit * Lit), StoryTone(0xE4, 0x70, 0x30), 0.80f * Fire), Alpha * FMath::Max(0.10f + 0.90f * Lit, 0.62f * Fire)); };
			Frame.Quad(Centre + DirA * Radius * 0.998f, Centre + DirB * Radius * 0.998f, Centre + DirB * Radius * 1.012f, Centre + DirA * Radius * 1.012f,
				Air(LitA, 0.95f), Air(LitB, 0.95f), Air(LitB, 0.42f), Air(LitA, 0.42f));
			Frame.Quad(Centre + DirA * Radius * 1.012f, Centre + DirB * Radius * 1.012f, Centre + DirB * Radius * 1.075f, Centre + DirA * Radius * 1.075f,
				Air(LitA, 0.42f), Air(LitB, 0.42f), Air(LitB, 0.0f), Air(LitA, 0.0f));
		}

		// Where the failsafe begins, and how much of the way from there to a place it has covered.
		const FVector3f Heart = FVector3f(-0.508f, 0.780f, 0.369f).GetSafeNormal();
		const auto Fallen = [&Heart, Burnt](const FVector3f& Ground, float Uneven)
		{
			return Burnt <= 0.0f ? -10.0f : Burnt - FMath::Acos(FMath::Clamp(Ground | Heart, -1.0f, 1.0f)) - (Uneven - 0.5f) * 0.34f;
		};

		const auto Turned = [SpinSin, SpinCos](const FVector3f& N) { return FVector3f(N.X * SpinCos - N.Z * SpinSin, N.Y, N.X * SpinSin + N.Z * SpinCos); };
		const uint32 First = static_cast<uint32>(Frame.Vertices.Num());
		for (int32 Ring = 0; Ring <= Rings; ++Ring)
		{
			// Rings lie closer together towards the limb, where the ground foreshortens.
			const float Out = FMath::Sin(0.25f * StoryTau * FMath::Lerp(0.18f, 1.0f, static_cast<float>(Ring) / static_cast<float>(Rings)));
			const float Depth = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Out * Out));
			for (int32 Spoke = 0; Spoke <= Spokes; ++Spoke)
			{
				const float Angle = FMath::Lerp(FromAngle, ToAngle, static_cast<float>(Spoke) / static_cast<float>(Spokes));
				const FVector2f Flat(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out);
				const FVector2f Screen = Centre + Flat * Radius;
				if (Screen.X < -60.0f * Unit || Screen.X > Frame.Size.X + 60.0f * Unit || Screen.Y > Frame.Size.Y + 40.0f * Unit)
				{
					// Out of the picture, and the ground costs time to work out.
					Frame.Vertices.Add({Screen, StoryTone(0x0A, 0x0E, 0x12)});
					continue;
				}
				const FVector3f Normal(Flat.X, -Flat.Y, Depth);
				const FVector3f Ground = Turned(Normal);
				const float Land = Rugged(Ground * 4.2f + FVector3f(11.0f, 3.0f, 7.0f));
				const float Cloud = Rise(0.50f, 0.72f, Rugged(FVector3f(Ground.X * 2.6f + 40.0f, Ground.Y * 5.2f, Ground.Z * 2.6f + Local * 0.01f)));
				const float Day = Rise(-0.10f, 0.66f, Normal | Sun);
				FLinearColor Color = Blend(StoryTone(0x2C, 0x33, 0x38), StoryTone(0x9A, 0x7C, 0x58), Rise(0.38f, 0.66f, Land));
				Color = Blend(Color, StoryTone(0xD2, 0xCB, 0xBE), Cloud * 0.75f);
				// Warm along the line where the day begins.
				Color = Blend(Color, StoryTone(0xE0, 0x90, 0x4A), 0.45f * Rise(0.0f, 0.18f, Day) * (1.0f - Rise(0.18f, 0.65f, Day)));
				const FLinearColor Night = Blend(StoryTone(0x0A, 0x0E, 0x12), StoryTone(0x16, 0x1D, 0x23), Land * 0.7f + Cloud * 0.5f);
				Color = Blend(Night, Color, Day);
				const float Haze = FMath::Pow(1.0f - Depth, 3.0f);
				Color = Blend(Color, Blend(StoryTone(0x1E, 0x30, 0x3A), StoryTone(0xE8, 0xC4, 0x92), Day), Haze * 0.75f);
				if (Burnt > 0.0f)
				{
					// A bright front, and behind it ground that glows, cools and disappears under smoke.
					const float Since = Fallen(Ground, Land);
					const float Cooled = Rise(0.10f, 1.30f, Since);
					const float Embers = Rise(0.46f, 0.70f, Land) * (1.0f - 0.45f * Cooled) + 0.42f * (1.0f - Cooled);
					FLinearColor Burning = Blend(StoryTone(0x1C, 0x0D, 0x09), StoryTone(0xE8, 0x66, 0x22), FMath::Min(1.0f, Embers));
					Burning = Blend(Burning, StoryTone(0x17, 0x12, 0x11), Cloud * 0.80f);
					Burning = Blend(Burning, StoryTone(0xB4, 0x4C, 0x20), Haze * 0.55f);
					Color = Blend(Color, Burning, Rise(-0.03f, 0.09f, Since));
					Color = Blend(Color, StoryTone(0xFF, 0xDC, 0xA4), Rise(-0.13f, 0.02f, Since) * (1.0f - Rise(0.03f, 0.22f, Since)));
				}
				Frame.Vertices.Add({Screen, Color});
			}
		}
		for (int32 Ring = 0; Ring < Rings; ++Ring)
		{
			for (int32 Spoke = 0; Spoke < Spokes; ++Spoke)
			{
				const uint32 A = First + static_cast<uint32>(Ring * (Spokes + 1) + Spoke);
				const uint32 B = A + static_cast<uint32>(Spokes + 1);
				Frame.Indices.Append({A, A + 1, B, B, A + 1, B + 1});
			}
		}

		// The colony itself: the lights of its districts and the line that joins them.
		const auto Place = [&](const FVector3f& Ground, FVector2f& Screen) -> float
		{
			const FVector3f Normal(Ground.X * SpinCos + Ground.Z * SpinSin, Ground.Y, Ground.Z * SpinCos - Ground.X * SpinSin);
			Screen = Centre + FVector2f(Normal.X, -Normal.Y) * Radius;
			return Normal.Z < 0.05f ? 0.0f : Rise(0.05f, 0.22f, Normal.Z) * (1.0f - Rise(-0.02f, 0.20f, Normal | Sun));
		};
		constexpr int32 Towns = 19;
		FVector3f Middle[Towns];
		for (int32 Town = 0; Town < Towns; ++Town)
		{
			const float Along = static_cast<float>(Town) / static_cast<float>(Towns - 1);
			const float X = FMath::Lerp(-0.60f, 0.44f, Along) + 0.05f * (Chance(Town * 9 + 501) - 0.5f);
			const float Y = 0.66f + 0.13f * FMath::Sin(Along * 5.5f) + 0.10f * (Chance(Town * 9 + 502) - 0.5f);
			const FVector3f Seen(X, Y, FMath::Sqrt(FMath::Max(0.02f, 1.0f - X * X - Y * Y)));
			const float Start = 0.55f;
			Middle[Town] = FVector3f(Seen.X * FMath::Cos(Start) - Seen.Z * FMath::Sin(Start), Seen.Y, Seen.X * FMath::Sin(Start) + Seen.Z * FMath::Cos(Start)).GetSafeNormal();
		}
		for (int32 Town = 0; Town + 1 < Towns; ++Town)
		{
			for (int32 Step = 0; Step < 7; ++Step)
			{
				FVector2f A;
				FVector2f B;
				const float SeenA = Place(FMath::Lerp(Middle[Town], Middle[Town + 1], static_cast<float>(Step) / 7.0f).GetSafeNormal(), A);
				const float SeenB = Place(FMath::Lerp(Middle[Town], Middle[Town + 1], static_cast<float>(Step + 1) / 7.0f).GetSafeNormal(), B);
				const float Stands = 1.0f - Rise(-0.10f, 0.02f, Fallen(Middle[Town], 0.5f));
				Frame.Line(A, B, 1.3f * Unit, Amber(0.50f * SeenA * Stands), Amber(0.50f * SeenB * Stands));
			}
		}
		for (int32 Town = 0; Town < Towns; ++Town)
		{
			// The lights come up one after another as the picture opens.
			const float On = Rise(0.7f + 0.14f * static_cast<float>(Town), 1.6f + 0.14f * static_cast<float>(Town), Local);
			FVector2f Screen;
			const float Seen = Place(Middle[Town], Screen) * On * (1.0f - Rise(-0.10f, 0.02f, Fallen(Middle[Town], 0.5f)));
			if (Seen <= 0.01f) continue;
			const float Spread = 0.022f + 0.040f * Chance(Town * 9 + 503);
			const FVector3f East = FVector3f::CrossProduct(FVector3f(0.0f, 1.0f, 0.0f), Middle[Town]).GetSafeNormal();
			const FVector3f North = FVector3f::CrossProduct(Middle[Town], East);
			Frame.Glow(Screen, Spread * Radius * 1.5f, Amber(0.34f * Seen), 0.62f);
			for (int32 Lamp = 0; Lamp < 60; ++Lamp)
			{
				const float Turn = Chance(Town * 97 + Lamp * 3 + 1) * StoryTau;
				const float Far = FMath::Pow(Chance(Town * 97 + Lamp * 3 + 2), 1.4f) * Spread;
				// Streets: half of the lamps line up on a grid.
				FVector2f Street(FMath::Cos(Turn) * Far, FMath::Sin(Turn) * Far);
				if (Lamp % 2 == 0) Street = FVector2f(FMath::FloorToFloat(Street.X * 230.0f) / 230.0f, FMath::FloorToFloat(Street.Y * 230.0f) / 230.0f);
				const FVector3f Off = East * Street.X + North * Street.Y;
				FVector2f Spot;
				const float Here = Place((Middle[Town] + Off).GetSafeNormal(), Spot) * On;
				const float Reach = (0.7f + 0.8f * Chance(Town * 97 + Lamp * 3)) * Unit;
				Frame.Box(Spot - FVector2f(Reach, Reach * 0.8f), Spot + FVector2f(Reach, Reach * 0.8f), Faded(Blend(Amber(), Bone(), Chance(Lamp + Town) * 0.7f), Here * (0.55f + 0.45f * Chance(Lamp * 7 + Town))));
			}
		}

		// The fleet.
		struct FBerth { float X; float Y; float Length; };
		const FBerth Berths[] = {{0.905f, 0.150f, 90.0f}, {0.800f, 0.105f, 120.0f}, {0.865f, 0.235f, 175.0f}, {0.655f, 0.175f, 230.0f}, {0.745f, 0.300f, 400.0f}};
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const FBerth& Berth = Berths[Index];
			const FVector2f At(Frame.Size.X * Berth.X - Local * Berth.Length * 0.040f * Unit, Frame.Size.Y * Berth.Y + FMath::Sin(Local * 0.5f + static_cast<float>(Index)) * 1.5f * Unit);
			PaintShip(Frame, At, Berth.Length * Unit, StoryTone(0x3A, 0x44, 0x4B), StoryTone(0xF0, 0xCF, 0x9C), 0.85f + 0.15f * FMath::Sin(Local * 9.0f + static_cast<float>(Index) * 2.0f), Rise(0.5f, 2.2f, Local));
		}
	}

	void PaintRuins(FAHStoryFrame& Frame, float Local, const FLinearColor& Sky, const FLinearColor& Fire, float FireX)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x07, 0x0A, 0x0D), Sky);
		const float Waver = 0.88f + 0.08f * FMath::Sin(Local * 5.1f) + 0.04f * FMath::Sin(Local * 13.7f);
		Frame.Glow(FVector2f(Frame.Size.X * FireX, Frame.Size.Y * 0.80f), Frame.Size.Y * 0.92f, Faded(Fire, 0.60f * Waver), 0.72f);
		PaintSkyline(Frame, Frame.Size.Y * 0.93f, Frame.Size.Y * 0.62f, -Local * 3.0f * Unit, 1207, Blend(Sky, StoryBlack, 0.30f), Blend(Sky, Fire, 0.28f), 0.05f);
		Frame.Glow(FVector2f(Frame.Size.X * FireX, Frame.Size.Y * 0.92f), Frame.Size.Y * 0.55f, Faded(Fire, 0.42f * Waver), 0.60f);
		PaintSkyline(Frame, Frame.Size.Y, Frame.Size.Y * 0.50f, -Local * 7.0f * Unit, 4409, StoryTone(0x0B, 0x0F, 0x12), StoryTone(0x12, 0x14, 0x15), 0.03f);
	}

	FStoryBody MakeBody(const FAHStoryFrame& Frame, float Local, const FLinearColor& Rim)
	{
		FStoryBody Body;
		// Drifts a little against the background, and breathes.
		Body.Origin = FVector2f(Frame.Size.X * 0.285f + Local * 2.4f * Frame.Size.Y / 1080.0f, Frame.Size.Y * (0.505f + 0.0022f * FMath::Sin(Local * 1.7f)));
		Body.Scale = Frame.Size.Y * 0.300f;
		Body.RimColor = Rim;
		Body.Top = StoryTone(0x1B, 0x21, 0x25);
		Body.Bottom = StoryTone(0x07, 0x09, 0x0B);
		return Body;
	}

	void PaintShoulders(FAHStoryFrame& Frame, FStoryBody Body, float Wide)
	{
		const float W = Wide;
		const FVector2f Torso[] = {
			{-0.20f, 0.36f}, {-0.44f * W, 0.52f}, {-0.86f * W, 0.68f}, {-1.05f * W, 1.02f}, {-1.12f * W, 1.70f}, {-0.6f, 2.05f},
			{0.6f, 2.05f}, {1.12f * W, 1.70f}, {1.05f * W, 1.02f}, {0.86f * W, 0.68f}, {0.44f * W, 0.52f}, {0.20f, 0.36f}};
		Body.RimWidth = 0.10f;
		PaintBody(Frame, Body, Torso, FVector2f(0.0f, 1.25f));
	}

	void PaintPad(FAHStoryFrame& Frame, FStoryBody Body, float Side, float Wide)
	{
		const FVector2f Pad[] = {{Side * 0.56f * Wide, 0.62f}, {Side * 0.92f * Wide, 0.60f}, {Side * 1.18f * Wide, 0.80f}, {Side * 1.20f * Wide, 1.16f}, {Side * 0.98f * Wide, 1.24f}, {Side * 0.70f * Wide, 0.96f}};
		Body.RimWidth = 0.08f;
		PaintBody(Frame, Body, Pad, FVector2f(Side * 0.94f * Wide, 0.92f));
	}

	void PaintRig(FAHStoryFrame& Frame, const FStoryBody& Body, const FLinearColor& Mark)
	{
		const auto P = [&Body](float X, float Y) { return Body.Origin + FVector2f(X, Y) * Body.Scale; };
		const FLinearColor Strap = StoryTone(0x05, 0x07, 0x08);
		const FLinearColor Lit = Faded(Body.RimColor, 0.30f);
		for (const float Side : {-1.0f, 1.0f})
		{
			Frame.Quad(P(Side * 0.36f, 0.56f), P(Side * 0.50f, 0.60f), P(Side * 0.46f, 1.42f), P(Side * 0.30f, 1.42f), Strap);
			Frame.Line(P(Side * 0.50f, 0.60f), P(Side * 0.46f, 1.42f), 1.6f, Lit);
		}
		Frame.Quad(P(-0.58f, 1.10f), P(0.58f, 1.10f), P(0.56f, 1.52f), P(-0.56f, 1.52f), StoryTone(0x10, 0x14, 0x17), StoryTone(0x18, 0x1D, 0x20), Strap, Strap);
		Frame.Line(P(-0.58f, 1.10f), P(0.58f, 1.10f), 1.6f, Faded(Lit, 0.4f), Lit);
		for (int32 Pouch = 0; Pouch < 3; ++Pouch)
		{
			const float X = -0.48f + 0.34f * static_cast<float>(Pouch);
			Frame.Quad(P(X, 1.18f), P(X + 0.28f, 1.18f), P(X + 0.27f, 1.50f), P(X + 0.01f, 1.50f), StoryTone(0x1C, 0x22, 0x26), StoryTone(0x22, 0x29, 0x2D), StoryTone(0x0A, 0x0D, 0x0F), StoryTone(0x0A, 0x0D, 0x0F));
			Frame.Line(P(X, 1.18f), P(X + 0.28f, 1.18f), 1.4f, Lit);
		}
		Frame.Box(P(0.20f, 0.86f), P(0.34f, 0.91f), Faded(Mark, 0.95f));
	}

	void PaintManticore(FAHStoryFrame& Frame, const FVector2f& At, float Scale, float Local)
	{
		const auto P = [&At, Scale](float X, float Y) { return At + FVector2f(X, Y) * Scale; };
		const float Unit = Frame.Size.Y / 1080.0f;
		FStoryBody Hull;
		Hull.Origin = At;
		Hull.Scale = Scale;
		Hull.RimColor = StoryTone(0xE8, 0xA0, 0x58);
		Hull.Top = StoryTone(0x22, 0x26, 0x26);
		Hull.Bottom = StoryTone(0x09, 0x0B, 0x0C);
		Hull.RimWidth = 0.03f;
		for (int32 Wheel = 0; Wheel < 4; ++Wheel)
		{
			const float X = -0.72f + 0.47f * static_cast<float>(Wheel);
			FVector2f Tyre[12];
			for (int32 Index = 0; Index < 12; ++Index)
			{
				const float Angle = StoryTau * static_cast<float>(Index) / 12.0f;
				Tyre[Index] = FVector2f(X + 0.19f * FMath::Cos(Angle), 0.24f + 0.19f * FMath::Sin(Angle));
			}
			PaintBody(Frame, Hull, Tyre, FVector2f(X, 0.24f), false);
			Frame.Glow(P(X, 0.24f), 0.075f * Scale, StoryTone(0x3A, 0x40, 0x42, 0.8f));
		}
		const FVector2f Lower[] = {{-1.02f, -0.02f}, {-0.90f, -0.22f}, {0.94f, -0.22f}, {1.04f, 0.04f}, {0.90f, 0.20f}, {-0.86f, 0.20f}};
		PaintBody(Frame, Hull, Lower, FVector2f(0.0f, 0.02f), false);
		const FVector2f Upper[] = {{-0.84f, -0.22f}, {-0.52f, -0.44f}, {0.62f, -0.44f}, {0.88f, -0.22f}};
		PaintBody(Frame, Hull, Upper, FVector2f(0.0f, -0.30f), false);
		const FVector2f Turret[] = {{-0.22f, -0.44f}, {-0.14f, -0.64f}, {0.30f, -0.66f}, {0.42f, -0.44f}};
		PaintBody(Frame, Hull, Turret, FVector2f(0.08f, -0.52f), false);
		Frame.Quad(P(-0.18f, -0.585f), P(-0.92f, -0.625f), P(-0.92f, -0.585f), P(-0.18f, -0.530f), StoryTone(0x20, 0x24, 0x25));
		Frame.Line(P(-0.18f, -0.585f), P(-0.92f, -0.625f), 1.6f * Unit, Faded(Hull.RimColor, 0.7f));
		Frame.Box(P(-0.62f, -0.36f), P(-0.44f, -0.29f), StoryTone(0xD8, 0x9A, 0x50, 0.55f));
		// Headlights that catch the dust.
		const float Hum = 0.92f + 0.08f * FMath::Sin(Local * 21.0f);
		const FVector2f Lamp = P(-0.95f, -0.08f);
		Frame.Quad(Lamp, Lamp, P(-3.6f, 0.52f), P(-3.6f, -0.62f), StoryTone(0xFF, 0xE2, 0xB0, 0.42f * Hum), StoryTone(0xFF, 0xE2, 0xB0, 0.42f * Hum), StoryTone(0xFF, 0xE2, 0xB0, 0.0f), StoryTone(0xFF, 0xE2, 0xB0, 0.0f));
		Frame.Glow(Lamp, 0.34f * Scale, StoryTone(0xFF, 0xDC, 0xA0, 0.75f * Hum));
		Frame.Glow(Lamp, 0.07f * Scale, StoryTone(0xFF, 0xF6, 0xE4, Hum));
	}

	void PaintLids(FAHStoryFrame& Frame, float Shut)
	{
		if (Shut <= 0.001f)
		{
			return;
		}
		constexpr int32 Steps = 32;
		const float Half = Frame.Size.Y * 0.5f;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			const auto Lid = [&](int32 Step)
			{
				const float Across = static_cast<float>(Step) / static_cast<float>(Steps) * 2.0f - 1.0f;
				// The lids meet at the corners first.
				return FMath::Min(1.02f, Shut * (1.0f + 0.55f * Across * Across)) * Half;
			};
			const float X0 = Frame.Size.X * static_cast<float>(Index) / static_cast<float>(Steps);
			const float X1 = Frame.Size.X * static_cast<float>(Index + 1) / static_cast<float>(Steps);
			const float Soft = 0.16f * Half * FMath::Min(1.0f, Shut * 6.0f);
			for (const float Side : {0.0f, 1.0f})
			{
				const float Edge = Side * Frame.Size.Y;
				const float Way = Side > 0.5f ? -1.0f : 1.0f;
				const float Y0 = Edge + Way * Lid(Index);
				const float Y1 = Edge + Way * Lid(Index + 1);
				Frame.Quad(FVector2f(X0, Edge), FVector2f(X1, Edge), FVector2f(X1, Y1), FVector2f(X0, Y0), StoryBlack);
				Frame.Quad(FVector2f(X0, Y0), FVector2f(X1, Y1), FVector2f(X1, Y1 + Way * Soft), FVector2f(X0, Y0 + Way * Soft), StoryBlack, StoryBlack, StoryNone, StoryNone);
			}
		}
	}
}
