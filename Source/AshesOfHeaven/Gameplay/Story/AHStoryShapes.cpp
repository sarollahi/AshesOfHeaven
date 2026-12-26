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

	FStoryPan::FStoryPan(const FVector2f& Frame, FVector2f Middle, float Zoom)
	{
		Extent = FVector2f(16.0f, 9.0f) * (FMath::Max(Frame.X / 16.0f, Frame.Y / 9.0f) * FMath::Max(1.0f, Zoom));
		const FVector2f Half(0.5f * Frame.X / Extent.X, 0.5f * Frame.Y / Extent.Y);
		Middle.X = FMath::Clamp(Middle.X, Half.X, FMath::Max(Half.X, 1.0f - Half.X));
		Middle.Y = FMath::Clamp(Middle.Y, Half.Y, FMath::Max(Half.Y, 1.0f - Half.Y));
		Corner = Frame * 0.5f - Middle * Extent;
	}

	FVector2f GetNetPlace(int32 Point)
	{
		return FVector2f(static_cast<float>(Point % (StoryNetColumns + 1)) / static_cast<float>(StoryNetColumns), static_cast<float>(Point / (StoryNetColumns + 1)) / static_cast<float>(StoryNetRows));
	}

	void PaintImage(FAHStoryFrame& Frame, EAHStoryImage Image, const FStoryPan& Pan, const FLinearColor& Color)
	{
		FAHStoryLayer& Sheet = Frame.Layers.AddDefaulted_GetRef();
		Sheet.Image = Image;
		for (const FVector2f& Place : {FVector2f(0.0f, 0.0f), FVector2f(1.0f, 0.0f), FVector2f(1.0f, 1.0f), FVector2f(0.0f, 1.0f)})
		{
			Sheet.Vertices.Add({Pan.At(Place), Color, Place});
		}
		Sheet.Indices.Append({0u, 1u, 2u, 0u, 2u, 3u});
	}

	void PaintNet(FAHStoryFrame& Frame, EAHStoryImage Image, const FStoryPan& Pan, TConstArrayView<FLinearColor> Colors)
	{
		check(Colors.Num() == StoryNetPoints);
		constexpr float Unseen = 0.002f;
		FAHStoryLayer Sheet;
		Sheet.Image = Image;
		for (int32 Row = 0; Row < StoryNetRows; ++Row)
		{
			for (int32 Column = 0; Column < StoryNetColumns; ++Column)
			{
				const int32 A = Row * (StoryNetColumns + 1) + Column;
				const int32 B = A + StoryNetColumns + 1;
				if (Colors[A].A <= Unseen && Colors[A + 1].A <= Unseen && Colors[B].A <= Unseen && Colors[B + 1].A <= Unseen) continue;
				const uint32 Upper = static_cast<uint32>(A);
				const uint32 Lower = static_cast<uint32>(B);
				Sheet.Indices.Append({Upper, Upper + 1, Lower, Lower, Upper + 1, Lower + 1});
			}
		}
		if (Sheet.Indices.IsEmpty())
		{
			return;
		}
		Sheet.Vertices.Reserve(StoryNetPoints);
		for (int32 Point = 0; Point < StoryNetPoints; ++Point)
		{
			const FVector2f Place = GetNetPlace(Point);
			Sheet.Vertices.Add({Pan.At(Place), Colors[Point], Place});
		}
		Frame.Layers.Add(MoveTemp(Sheet));
	}

	namespace
	{
		// Where Scripts/art/PaintErebus.py puts the planet: MIDDLE, RADIUS and HEART, in heights of the picture.
		const FVector2f ErebusMiddle(0.62f * 16.0f / 9.0f, 1.62f);
		constexpr float ErebusRadius = 1.30f;
		const FVector3f ErebusHeart(-0.36f, 0.80f, 0.48f);

		struct FErebusPoint
		{
			/** The place on the planet, or the nearest one for the sky beside it. */
			FVector3f Ground = FVector3f(0.0f, 0.0f, 1.0f);
			/** How far over the ground from the Cathedral, in radians. */
			float Away = 0.0f;
			/** 1 on the planet, 0 in the sky. */
			float Solid = 0.0f;
		};

		FErebusPoint GetErebusPoint(const FVector2f& Place)
		{
			const FVector3f Heart = ErebusHeart.GetSafeNormal();
			const float X = (Place.X * 16.0f / 9.0f - ErebusMiddle.X) / ErebusRadius;
			const float Y = (ErebusMiddle.Y - Place.Y) / ErebusRadius;
			const float Out = FMath::Sqrt(X * X + Y * Y);
			FErebusPoint Here;
			Here.Ground = Out < 1.0f ? FVector3f(X, Y, FMath::Sqrt(1.0f - Out * Out)) : FVector3f(X / Out, Y / Out, 0.0f);
			Here.Solid = 1.0f - Rise(0.985f, 1.015f, Out);
			// In space a wave goes straight on from the edge.
			Here.Away = Out < 1.0f ? FMath::Acos(FMath::Clamp(Here.Ground | Heart, -1.0f, 1.0f)) : 0.36f + FMath::Sqrt(FMath::Square(X - Heart.X) + FMath::Square(Y - Heart.Y));
			return Here;
		}

		/** What the net shows never changes, only what happens there. */
		const TArray<FErebusPoint>& GetErebusNet()
		{
			static const TArray<FErebusPoint> Net = []()
			{
				TArray<FErebusPoint> Made;
				Made.Reserve(StoryNetPoints);
				for (int32 Point = 0; Point < StoryNetPoints; ++Point)
				{
					Made.Add(GetErebusPoint(GetNetPlace(Point)));
				}
				return Made;
			}();
			return Net;
		}

		/**
		 * When the fire comes to each place: how far it has run by then, in radians. The edge of the fire is
		 * the one thing everybody looks at, so this net has several steps to one of the ordinary net.
		 */
		struct FErebusFire
		{
			static constexpr int32 Steps = 4;
			static constexpr int32 Columns = StoryNetColumns * Steps;
			static constexpr int32 Rows = StoryNetRows * Steps;
			/** Nothing burns before it has run this far, so that a net without fire is empty. */
			static constexpr float First = 0.12f;
			TArray<float> Reached;
			/** 1 on the planet, 0 in the sky, like in the ordinary net. */
			TArray<float> Solid;
			/** The first and the last moment of each cell of the ordinary net. */
			TArray<FVector2f> Cells;

			static int32 GetIndex(int32 Column, int32 Row) { return Row * (Columns + 1) + Column; }
			float At(int32 Column, int32 Row) const { return Reached[GetIndex(Column, Row)]; }

			FErebusFire()
			{
				const FVector3f Heart = ErebusHeart.GetSafeNormal();
				Reached.Reserve((Columns + 1) * (Rows + 1));
				Solid.Reserve((Columns + 1) * (Rows + 1));
				for (int32 Row = 0; Row <= Rows; ++Row)
				{
					for (int32 Column = 0; Column <= Columns; ++Column)
					{
						const FErebusPoint Here = GetErebusPoint(FVector2f(static_cast<float>(Column) / static_cast<float>(Columns), static_cast<float>(Row) / static_cast<float>(Rows)));
						const float Over = FMath::Acos(FMath::Clamp(Here.Ground | Heart, -1.0f, 1.0f));
						Solid.Add(Here.Solid);
						// It begins as a point and does not run evenly.
						Reached.Add(First + FMath::Max(0.0f, Over + (Rugged(Here.Ground * 6.0f + FVector3f(11.0f, 3.0f, 7.0f)) - 0.5f) * 0.85f * Rise(0.0f, 0.35f, Over)));
					}
				}
				Cells.Reserve(StoryNetColumns * StoryNetRows);
				for (int32 Row = 0; Row < StoryNetRows; ++Row)
				{
					for (int32 Column = 0; Column < StoryNetColumns; ++Column)
					{
						FVector2f Span(At(Column * Steps, Row * Steps), 0.0f);
						for (int32 Step = 0; Step < (Steps + 1) * (Steps + 1); ++Step)
						{
							const float Here = At(Column * Steps + Step % (Steps + 1), Row * Steps + Step / (Steps + 1));
							Span = FVector2f(FMath::Min(Span.X, Here), FMath::Max(Span.Y, Here));
						}
						Cells.Add(Span);
					}
				}
			}
		};

		const FErebusFire& GetErebusFire()
		{
			static const FErebusFire Fire;
			return Fire;
		}

		/**
		 * A picture over the part of the planet that the fire has come to. GetColor takes the time since then,
		 * and changes only between From and To. Before it there must be nothing. bGroundOnly leaves out the sky.
		 */
		template <typename TGetColor>
		void PaintBurning(FAHStoryFrame& Frame, EAHStoryImage Image, const FStoryPan& Pan, float Burnt, float From, float To, bool bGroundOnly, const TGetColor& GetColor)
		{
			constexpr int32 Steps = FErebusFire::Steps;
			const FErebusFire& Fire = GetErebusFire();
			const FLinearColor After = GetColor(To);
			FAHStoryLayer Sheet;
			Sheet.Image = Image;
			for (int32 Row = 0; Row < StoryNetRows; ++Row)
			{
				for (int32 Column = 0; Column < StoryNetColumns; ++Column)
				{
					const FVector2f& Cell = Fire.Cells[Row * StoryNetColumns + Column];
					const bool bDone = Burnt - Cell.Y >= To;
					if (Burnt - Cell.X <= From || (bDone && After.A <= 0.0f)) continue;
					if (bGroundOnly && Fire.Solid[FErebusFire::GetIndex((Column + 1) * Steps, (Row + 1) * Steps)] <= 0.0f && Fire.Solid[FErebusFire::GetIndex(Column * Steps, (Row + 1) * Steps)] <= 0.0f) continue;
					// Where nothing changes one large cell shows the same, and the glow ahead needs half as many.
					// Their edges meet the small ones exactly.
					const int32 Across = bDone ? 1 : Burnt - Cell.X < -0.03f ? Steps / 2 : Steps;
					const int32 Stride = Steps / Across;
					const uint32 Base = static_cast<uint32>(Sheet.Vertices.Num());
					for (int32 Down = 0; Down <= Across; ++Down)
					{
						for (int32 Right = 0; Right <= Across; ++Right)
						{
							const int32 X = Column * Steps + Right * Stride;
							const int32 Y = Row * Steps + Down * Stride;
							const FVector2f Place(static_cast<float>(X) / static_cast<float>(FErebusFire::Columns), static_cast<float>(Y) / static_cast<float>(FErebusFire::Rows));
							const FLinearColor Color = bDone ? After : GetColor(Burnt - Fire.At(X, Y));
							Sheet.Vertices.Add({Pan.At(Place), bGroundOnly ? Faded(Color, Fire.Solid[FErebusFire::GetIndex(X, Y)]) : Color, Place});
							if (Down < Across && Right < Across)
							{
								const uint32 Upper = Base + static_cast<uint32>(Down * (Across + 1) + Right);
								const uint32 Lower = Upper + static_cast<uint32>(Across + 1);
								Sheet.Indices.Append({Upper, Upper + 1, Lower, Lower, Upper + 1, Lower + 1});
							}
						}
					}
				}
			}
			if (!Sheet.Indices.IsEmpty())
			{
				Frame.Layers.Add(MoveTemp(Sheet));
			}
		}

		FVector2f GetHeartPlace(const FStoryPan& Pan)
		{
			return Pan.At(FVector2f((ErebusMiddle.X + ErebusHeart.X * ErebusRadius) * 9.0f / 16.0f, ErebusMiddle.Y - ErebusHeart.Y * ErebusRadius));
		}

		FStoryPan GetColonyPan(const FVector2f& Size, float Local)
		{
			return FStoryPan(Size, FVector2f(0.46f, 0.56f), 1.02f + 0.16f * (1.0f - FMath::Exp(-0.045f * Local)));
		}
	}

	void PaintColony(FAHStoryFrame& Frame, float Local, float Burnt)
	{
		const FStoryPan Pan = GetColonyPan(Frame.Size, Local);
		PaintImage(Frame, EAHStoryImage::Erebus, Pan);
		if (Burnt > 0.0f)
		{
			// Behind the front a sea of fire, and behind that a crust that still glows.
			PaintBurning(Frame, EAHStoryImage::ErebusFire, Pan, Burnt, 0.0f, 0.06f, false, [](float Since)
			{
				return FLinearColor(1.0f, 1.0f, 1.0f, Rise(0.0f, 0.06f, Since));
			});
			TArray<FLinearColor> Crust;
			Crust.Reserve(StoryNetPoints);
			const FErebusFire& Fire = GetErebusFire();
			for (int32 Point = 0; Point < StoryNetPoints; ++Point)
			{
				const int32 Column = Point % (StoryNetColumns + 1) * FErebusFire::Steps;
				const int32 Row = Point / (StoryNetColumns + 1) * FErebusFire::Steps;
				Crust.Add(FLinearColor(1.0f, 1.0f, 1.0f, Rise(0.40f, 1.70f, Burnt - Fire.At(Column, Row))));
			}
			PaintNet(Frame, EAHStoryImage::ErebusBurnt, Pan, Crust);
			// The front: the ground lights up before it, then a thin line too bright to look at.
			PaintBurning(Frame, EAHStoryImage::Plain, Pan, Burnt, -0.10f, 0.075f, true, [](float Since)
			{
				const float Hot = Rise(-0.014f, 0.008f, Since) * (1.0f - Rise(0.012f, 0.075f, Since));
				const float Ahead = 0.45f * FMath::Square(Rise(-0.10f, 0.02f, Since)) * (1.0f - Rise(0.0f, 0.075f, Since));
				return Blend(StoryTone(0xFF, 0x7A, 0x24, Ahead), StoryTone(0xFF, 0xEC, 0xBE, 0.96f), Hot);
			});
			// It begins with a flash that can be seen from orbit.
			const FVector2f Heart = GetHeartPlace(Pan);
			const float Flash = Rise(0.0f, 0.015f, Burnt) * FMath::Exp(-5.0f * Burnt);
			const float Unit = Frame.Size.Y / 1080.0f;
			Frame.Glow(Heart, (620.0f + 900.0f * Burnt) * Unit, StoryTone(0xFF, 0x9A, 0x48, 0.70f * Flash));
			Frame.Glow(Heart, (250.0f + 700.0f * Burnt) * Unit, StoryTone(0xFF, 0xDC, 0xA0, Flash));
			Frame.Glow(Heart, (110.0f + 500.0f * Burnt) * Unit, StoryTone(0xFF, 0xFC, 0xF4, Flash));
			Frame.Glow(Heart, (60.0f + 300.0f * Burnt) * Unit, StoryTone(0xFF, 0xFF, 0xFF, Flash));
		}
		// The fleet is much nearer than the planet, and on its way. What burns below colours it.
		const FLinearColor Shine = Blend(FLinearColor::White, StoryTone(0xFF, 0xA8, 0x6C), 0.85f * Rise(0.2f, 1.3f, Burnt) * (1.0f - 0.45f * Rise(1.6f, 3.2f, Burnt)));
		PaintImage(Frame, EAHStoryImage::ErebusFleet, FStoryPan(Frame.Size, FVector2f(0.5f + 0.004f * Local, 0.40f), 1.02f + 0.24f * (1.0f - FMath::Exp(-0.040f * Local))), Shine);
	}

	void PaintColonySignal(FAHStoryFrame& Frame, float Local, float Since)
	{
		if (Since <= 0.0f)
		{
			return;
		}
		constexpr float Speed = 0.30f;
		constexpr float Apart = 2.1f;
		constexpr float Farthest = 2.6f;
		TArray<float, TInlineAllocator<8>> Waves;
		for (float Age = FMath::Fmod(Since, Apart); Age < Since + 0.001f && Age * Speed < Farthest; Age += Apart)
		{
			Waves.Add(Age * Speed);
		}
		const FStoryPan Pan = GetColonyPan(Frame.Size, Local);
		TArray<FLinearColor> Light;
		Light.Reserve(StoryNetPoints);
		for (const FErebusPoint& Here : GetErebusNet())
		{
			float Bright = 0.0f;
			for (const float Reach : Waves)
			{
				// Sharp in front and long behind.
				const float Behind = Reach - Here.Away;
				Bright += FMath::Exp(-FMath::Square(Behind / (Behind < 0.0f ? 0.022f : 0.085f))) * (1.0f - Reach / Farthest);
			}
			Light.Add(StoryTone(0xB4, 0xEC, 0xFA, FMath::Min(1.0f, Bright) * FMath::Lerp(0.16f, 0.46f, Here.Solid)));
		}
		PaintNet(Frame, EAHStoryImage::Plain, Pan, Light);
		const FVector2f Source = GetHeartPlace(Pan);
		const float Unit = Frame.Size.Y / 1080.0f;
		const float Beat = 0.62f + 0.38f * FMath::Exp(-FMath::Fmod(Since, Apart) * 1.6f);
		Frame.Glow(Source, 120.0f * Unit, StoryTone(0xA8, 0xE4, 0xF6, 0.42f * Beat * Rise(0.0f, 0.5f, Since)));
		Frame.Glow(Source, 26.0f * Unit, StoryTone(0xF2, 0xFD, 0xFF, 0.95f * Beat * Rise(0.0f, 0.3f, Since)));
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
