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
