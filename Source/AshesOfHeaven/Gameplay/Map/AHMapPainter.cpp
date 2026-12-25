#include "Gameplay/Map/AHMapPainter.h"

void FAHMapSurvey::Allocate(const FVector2D& InMin, const FVector2D& InMax, float InCellSize)
{
	Min = InMin;
	CellSize = InCellSize;
	Width = FMath::FloorToInt32((InMax.X - InMin.X) / InCellSize);
	Height = FMath::FloorToInt32((InMax.Y - InMin.Y) / InCellSize);
	const int32 Count = Width * Height;
	Relief.Init(0.0f, Count);
	Kind.Init(EAHMapKind::Nothing, Count);
	Blocked.Init(0, Count);
	Reach.Init(0, Count);
}

void FAHMapSurvey::FloodReach(const TArray<FVector2D>& Seeds)
{
	TArray<int32> Open;
	const auto Visit = [this, &Open](int32 X, int32 Y)
	{
		if (X < 0 || Y < 0 || X >= Width || Y >= Height)
		{
			return;
		}
		const int32 Cell = Index(X, Y);
		if (!Reach[Cell] && !Blocked[Cell])
		{
			Reach[Cell] = 1;
			Open.Add(Cell);
		}
	};
	for (const FVector2D& Seed : Seeds)
	{
		Visit(FMath::FloorToInt32((Seed.X - Min.X) / CellSize), FMath::FloorToInt32((Seed.Y - Min.Y) / CellSize));
	}
	for (int32 Next = 0; Next < Open.Num(); ++Next)
	{
		const int32 X = Open[Next] % Width;
		const int32 Y = Open[Next] / Width;
		Visit(X + 1, Y);
		Visit(X - 1, Y);
		Visit(X, Y + 1);
		Visit(X, Y - 1);
	}
}

namespace AHMapPainter
{
	namespace
	{
		using FScalars = TArray<float>;

		struct FTone
		{
			float R, G, B;
		};

		// The HUD palette, set back far enough that markers stay the brightest thing on the map.
		constexpr FTone GroundTone{68.0f, 77.0f, 79.0f};
		constexpr FTone RoadTone{118.0f, 117.0f, 108.0f};
		constexpr FTone RubbleTone{106.0f, 99.0f, 84.0f};
		constexpr FTone RoofTone{112.0f, 117.0f, 115.0f};
		constexpr FTone CoverTone{176.0f, 170.0f, 153.0f};
		constexpr FTone WreckTone{134.0f, 106.0f, 72.0f};
		constexpr FTone EdgeTone{222.0f, 214.0f, 196.0f};
		constexpr FTone FarTone{24.0f, 29.0f, 33.0f};
		constexpr FTone VoidTone{10.0f, 13.0f, 16.0f};

		float Smooth(float From, float To, float Value)
		{
			const float T = FMath::Clamp((Value - From) / (To - From), 0.0f, 1.0f);
			return T * T * (3.0f - 2.0f * T);
		}

		/** Box blur, edges repeated. Two passes of a running sum, so radius costs nothing. */
		FScalars Blur(const FScalars& In, int32 Width, int32 Height, int32 Radius)
		{
			FScalars Middle, Out;
			Middle.SetNumUninitialized(In.Num());
			Out.SetNumUninitialized(In.Num());
			const float Scale = 1.0f / static_cast<float>(2 * Radius + 1);
			for (int32 Y = 0; Y < Height; ++Y)
			{
				const float* Row = In.GetData() + Y * Width;
				double Sum = 0.0;
				for (int32 K = -Radius; K <= Radius; ++K) Sum += Row[FMath::Clamp(K, 0, Width - 1)];
				for (int32 X = 0; X < Width; ++X)
				{
					Middle[Y * Width + X] = static_cast<float>(Sum) * Scale;
					Sum += Row[FMath::Min(X + Radius + 1, Width - 1)] - Row[FMath::Max(X - Radius, 0)];
				}
			}
			TArray<double> Sums;
			Sums.Init(0.0, Width);
			for (int32 K = -Radius; K <= Radius; ++K)
			{
				const float* Row = Middle.GetData() + FMath::Clamp(K, 0, Height - 1) * Width;
				for (int32 X = 0; X < Width; ++X) Sums[X] += Row[X];
			}
			for (int32 Y = 0; Y < Height; ++Y)
			{
				const float* Entering = Middle.GetData() + FMath::Min(Y + Radius + 1, Height - 1) * Width;
				const float* Leaving = Middle.GetData() + FMath::Max(Y - Radius, 0) * Width;
				float* Target = Out.GetData() + Y * Width;
				for (int32 X = 0; X < Width; ++X)
				{
					Target[X] = static_cast<float>(Sums[X]) * Scale;
					Sums[X] += Entering[X] - Leaving[X];
				}
			}
			return Out;
		}

		/** Repeatable noise in 0..1, so the ground has grain without a texture. */
		float Grain(int32 X, int32 Y)
		{
			uint32 Hash = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u;
			Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
			return static_cast<float>((Hash ^ (Hash >> 16)) & 0xFFFFu) / 65535.0f;
		}
	}

	void Paint(const FAHMapSurvey& Survey, int32 Scale, TArray<FColor>& OutPixels)
	{
		const int32 W = Survey.Width;
		const int32 H = Survey.Height;
		const int32 Count = W * H;
		if (Count == 0 || Scale < 1)
		{
			OutPixels.Reset();
			return;
		}

		FScalars Structure, Cover, Wreck, Rubble, Road, Empty, Reach, Overhead, GroundHeight, Noise, Shadow, Tall;
		for (FScalars* Field : {&Structure, &Cover, &Wreck, &Rubble, &Road, &Empty, &Reach, &Overhead, &GroundHeight, &Noise, &Shadow, &Tall})
		{
			Field->Init(0.0f, Count);
		}
		FScalars Caster;
		Caster.Init(0.0f, Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const float Relief = Survey.Relief[I];
			const EAHMapKind Kind = Survey.Kind[I];
			const bool bReach = Survey.Reach[I] != 0;
			// Reachable with something well above it: a roof, a pipe or a gantry to walk under.
			const bool bUnder = bReach && Relief > 190.0f;
			const bool bSolid = !bUnder && Relief > 25.0f;
			Reach[I] = bReach ? 1.0f : 0.0f;
			Overhead[I] = bUnder ? 1.0f : 0.0f;
			Structure[I] = Kind == EAHMapKind::Structure && bSolid && Relief > 45.0f ? 1.0f : 0.0f;
			Cover[I] = Kind == EAHMapKind::Cover && bSolid ? 1.0f : 0.0f;
			Wreck[I] = Kind == EAHMapKind::Wreck && bSolid ? 1.0f : 0.0f;
			Rubble[I] = Kind == EAHMapKind::Rubble && !bUnder && Relief > 12.0f ? 1.0f : 0.0f;
			Road[I] = Kind == EAHMapKind::Road ? 1.0f : 0.0f;
			Empty[I] = Kind == EAHMapKind::Nothing && !bReach ? 1.0f : 0.0f;
			Tall[I] = Smooth(150.0f, 1400.0f, Relief);
			Noise[I] = Grain(I % W, I / W);
			const bool bStands = Structure[I] + Cover[I] + Wreck[I] > 0.0f;
			GroundHeight[I] = bStands || bUnder ? 0.0f : FMath::Clamp(Relief, -60.0f, 120.0f);
			Caster[I] = bStands ? FMath::Min(Relief, 560.0f) : 0.0f;
		}

		// Sun in the north west at 40 degrees: a cell is in shade when something up-sun is taller
		// than the ray at that distance.
		const float RayRise = Survey.CellSize * 1.41421f * 0.84f;
		for (int32 Y = 0; Y < H; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				for (int32 Step = 1; Step <= FMath::Min(22, FMath::Min(X, Y)); ++Step)
				{
					if (Caster[(Y - Step) * W + X - Step] > Caster[Y * W + X] + Step * RayRise)
					{
						Shadow[Y * W + X] = 1.0f;
						break;
					}
				}
			}
		}

		FScalars Solid;
		Solid.Init(0.0f, Count);
		for (int32 I = 0; I < Count; ++I) Solid[I] = FMath::Min(1.0f, Structure[I] + Cover[I] + Wreck[I]);
		const FScalars Contact = Blur(Blur(Solid, W, H, 3), W, H, 3);
		const FScalars Bevel = Blur(Structure, W, H, 2);
		const FScalars PlayArea = Blur(Blur(Reach, W, H, 3), W, H, 2);
		const FScalars Near = Blur(Blur(Reach, W, H, 9), W, H, 7);
		const FScalars Patches = Blur(Blur(Noise, W, H, 9), W, H, 9);
		const FScalars Speckle = Blur(Noise, W, H, 1);
		GroundHeight = Blur(GroundHeight, W, H, 1);
		Shadow = Blur(Shadow, W, H, 1);

		// A little blur before the threshold rounds the stair steps of the cells into clean outlines.
		const auto Outline = [W, H](FScalars& Field)
		{
			const FScalars Soft = Blur(Field, W, H, 1);
			for (int32 I = 0; I < Field.Num(); ++I) Field[I] = Field[I] * 0.45f + Soft[I] * 0.55f;
		};
		for (FScalars* Field : {&Structure, &Cover, &Wreck, &Rubble, &Road, &Empty, &Overhead}) Outline(*Field);

		OutPixels.SetNumUninitialized(Count * Scale * Scale);
		const int32 OutWidth = W * Scale;
		for (int32 PY = 0; PY < H * Scale; ++PY)
		{
			const float V = FMath::Clamp((PY + 0.5f) / Scale - 0.5f, 0.0f, H - 1.001f);
			const int32 Y0 = FMath::FloorToInt32(V);
			const float FY = V - Y0;
			for (int32 PX = 0; PX < OutWidth; ++PX)
			{
				const float U = FMath::Clamp((PX + 0.5f) / Scale - 0.5f, 0.0f, W - 1.001f);
				const int32 X0 = FMath::FloorToInt32(U);
				const float FX = U - X0;
				const int32 I = Y0 * W + X0;
				const float A = (1.0f - FX) * (1.0f - FY), B = FX * (1.0f - FY), C = (1.0f - FX) * FY, D = FX * FY;
				const auto Read = [I, W, A, B, C, D](const FScalars& Field)
				{
					return Field[I] * A + Field[I + 1] * B + Field[I + W] * C + Field[I + W + 1] * D;
				};
				// Rise toward the north west, so slopes facing the sun are bright.
				const auto Slope = [I, W, FX, FY](const FScalars& Field)
				{
					const float AlongX = FMath::Lerp(Field[I + 1] - Field[I], Field[I + W + 1] - Field[I + W], FY);
					const float AlongY = FMath::Lerp(Field[I + W] - Field[I], Field[I + W + 1] - Field[I + 1], FX);
					return AlongX + AlongY;
				};

				const float Play = Smooth(0.25f, 0.75f, Read(PlayArea));
				const float Close = Smooth(0.02f, 0.30f, Read(Near));
				const float Light = FMath::Clamp(1.0f + Slope(GroundHeight) * 0.030f, 0.55f, 1.6f)
					* (0.90f + 0.20f * Read(Speckle)) * (1.0f + (Read(Patches) - 0.5f) * 2.4f);

				FTone Tone{GroundTone.R * Light, GroundTone.G * Light, GroundTone.B * Light};
				const auto Over = [&Tone](const FTone& Colour, float Shade, float Alpha)
				{
					Tone.R += (Colour.R * Shade - Tone.R) * Alpha;
					Tone.G += (Colour.G * Shade - Tone.G) * Alpha;
					Tone.B += (Colour.B * Shade - Tone.B) * Alpha;
				};
				const auto Dim = [&Tone](float Factor)
				{
					Tone.R *= Factor;
					Tone.G *= Factor;
					Tone.B *= Factor;
				};

				Over(RoadTone, Light, Smooth(0.38f, 0.62f, Read(Road)) * 0.92f);
				Over(RubbleTone, Light, Smooth(0.38f, 0.62f, Read(Rubble)) * 0.88f);
				Dim(1.0f - 0.50f * FMath::Clamp(Read(Contact) * 1.4f, 0.0f, 1.0f));
				Dim(1.0f - 0.46f * Smooth(0.2f, 0.8f, Read(Shadow)));
				Over(RoofTone, 0.72f, Smooth(0.38f, 0.62f, Read(Overhead)) * 0.40f);

				// Ground outside the fight: darker, colder, hatched.
				const float Outside = 1.0f - Play;
				const float Hatch = (PX + PY) % (7 * Scale) < Scale ? 1.35f : 1.0f;
				Over(FarTone, 1.0f, Outside * 0.55f);
				Dim(FMath::Lerp(1.0f, 0.62f * Hatch, Outside));

				const float StructureAt = Read(Structure);
				const float Lit = 1.0f + FMath::Clamp(Slope(Bevel) * 1.5f, -0.45f, 0.55f);
				const float Roof = Smooth(0.38f, 0.62f, StructureAt);
				const float Rise = 0.86f + 0.26f * Read(Tall);
				Over(FarTone, Lit * (1.15f + 0.55f * Read(Tall)), Roof);
				Over(RoofTone, Lit * Rise, Roof * Close);
				const float RoofEdge = Smooth(0.36f, 0.50f, StructureAt) * (1.0f - Smooth(0.62f, 0.80f, StructureAt));
				Over(EdgeTone, 1.0f, RoofEdge * FMath::Lerp(0.13f, 0.82f, Close));

				const auto Object = [&](const FScalars& Field, const FTone& Colour)
				{
					const float At = Read(Field);
					Over(Colour, FMath::Lerp(0.42f, 1.0f, Close), Smooth(0.36f, 0.58f, At));
					Over(EdgeTone, 1.0f, Smooth(0.36f, 0.48f, At) * (1.0f - Smooth(0.60f, 0.82f, At)) * 0.55f * Close);
				};
				Object(Wreck, WreckTone);
				Object(Cover, CoverTone);
				Over(VoidTone, 1.0f, Smooth(0.38f, 0.62f, Read(Empty)));

				// The picture is sampled past its edge when the player stands near it. A void rim is
				// what gets repeated there.
				if (PX == 0 || PY == 0 || PX == OutWidth - 1 || PY == H * Scale - 1) Tone = VoidTone;
				const auto Byte = [](float Value) { return static_cast<uint8>(FMath::Clamp(Value, 0.0f, 255.0f)); };
				OutPixels[PY * OutWidth + PX] = FColor(Byte(Tone.R), Byte(Tone.G), Byte(Tone.B), 255);
			}
		}
	}
}
