#include "Gameplay/Story/AHStoryPainter.h"

#include "Gameplay/Story/AHStoryShapes.h"

namespace AHStoryArt
{
namespace
{
	/** Where the skip hint ends, as a part of the width, and how far left of there the next hint ends. */
	constexpr float StoryHintsRight = 0.930f;
	constexpr float StoryHintsApart = 250.0f;

	// ---------------------------------------------------------------------------------------------
	// The colony's districts, going dark
	// ---------------------------------------------------------------------------------------------

	struct FStoryView
	{
		FVector3f Eye;
		FVector3f Right;
		FVector3f Up;
		FVector3f Forward;
		FVector2f Middle;
		float Focal = 1.0f;

		bool Project(const FVector3f& Point, FVector2f& Out) const
		{
			const FVector3f Offset = Point - Eye;
			const float Depth = Offset | Forward;
			if (Depth < 0.5f) return false;
			Out = Middle + FVector2f(Offset | Right, -(Offset | Up)) * (Focal / Depth);
			return true;
		}
	};

	struct FStoryDistrict
	{
		FVector3f At;
		/** When it stops answering; never for the ones that hold. */
		float Lost = 1000.0f;
		bool bNine = false;
	};

	struct FStoryBlock
	{
		FVector3f Min;
		FVector3f Max;
		float Depth = 0.0f;
		int32 District = 0;
		int32 Seed = 0;
	};

	void PaintNetwork(FAHStoryFrame& Frame, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x06, 0x09, 0x0C), StoryTone(0x0E, 0x14, 0x18));

		FStoryView View;
		const float Swing = 1.86f - 0.022f * Local;
		const FVector3f Target(0.3f + 0.17f * Local, 0.5f, 0.0f);
		View.Eye = Target + FVector3f(FMath::Cos(Swing) * 12.4f, FMath::Sin(Swing) * 12.4f, 7.4f - 0.10f * Local);
		View.Forward = (Target - View.Eye).GetSafeNormal();
		View.Right = FVector3f::CrossProduct(FVector3f(0.0f, 0.0f, 1.0f), View.Forward).GetSafeNormal();
		View.Up = FVector3f::CrossProduct(View.Forward, View.Right);
		View.Middle = FVector2f(Frame.Size.X * 0.53f, Frame.Size.Y * 0.40f);
		View.Focal = Frame.Size.Y * 1.14f;

		TArray<FStoryDistrict> Districts;
		for (int32 Row = -4; Row <= 3; ++Row)
		{
			for (int32 Column = -5; Column <= 5; ++Column)
			{
				FStoryDistrict District;
				District.At = FVector3f(2.0f * static_cast<float>(Column) + ((Row & 1) != 0 ? 1.0f : 0.0f), 1.74f * static_cast<float>(Row), 0.0f);
				if (District.At.X * District.At.X * 0.62f + District.At.Y * District.At.Y > 52.0f) continue;
				District.bNine = Row == 0 && Column == 2;
				const float Front = District.At.X + 0.34f * District.At.Y;
				if (Front < 3.9f && !District.bNine)
				{
					District.Lost = 1.7f + (Front + 9.0f) * 0.50f + 0.7f * Chance(Row * 31 + Column * 7 + 900);
				}
				Districts.Add(District);
			}
		}

		const auto Life = [Local](const FStoryDistrict& District)
		{
			const float Since = Local - District.Lost;
			if (Since < -0.55f) return 1.0f;
			if (Since < 0.0f) return FMath::Frac(Since * 6.5f) > 0.45f ? 0.95f : 0.25f;
			return FMath::Max(0.0f, 0.5f - Since * 1.6f);
		};
		const auto Fog = [&View](const FVector3f& Point) { return 1.0f - Rise(10.5f, 23.0f, (Point - View.Eye) | View.Forward); };

		// Ground plates.
		for (const FStoryDistrict& District : Districts)
		{
			const float Lit = Life(District);
			const float Since = Local - District.Lost;
			const float Wound = Since > 0.0f ? FMath::Exp(-Since * 0.8f) : 0.0f;
			const float Clear = Fog(District.At);
			FVector2f Corner[6];
			bool bSeen = true;
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const float Angle = StoryTau * (static_cast<float>(Index) + 0.5f) / 6.0f;
				bSeen &= View.Project(District.At + FVector3f(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * 1.09f, Corner[Index]);
			}
			FVector2f Heart;
			bSeen &= View.Project(District.At, Heart);
			if (!bSeen) continue;
			const FLinearColor Plate = Blend(StoryTone(0x0B, 0x10, 0x13), District.bNine ? StoryTone(0x7A, 0x55, 0x2C) : StoryTone(0x1B, 0x2A, 0x31), Lit);
			FLinearColor Edge = Blend(StoryTone(0x1A, 0x22, 0x27), District.bNine ? Amber() : Signal(0.65f), Lit);
			Edge = Blend(Edge, Alarm(), Wound);
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const FVector2f A = Corner[Index];
				const FVector2f B = Corner[(Index + 1) % 6];
				const FLinearColor Middle = Faded(Blend(Plate, Alarm(), Wound * 0.22f), Clear);
				Frame.Quad(Heart, A, B, Heart, Middle, Faded(Plate, Clear * 0.8f), Faded(Plate, Clear * 0.8f), Middle);
				Frame.Line(A, B, (District.bNine ? 4.2f : 1.4f) * Unit, Faded(Edge, Clear * (District.bNine ? 1.0f : 0.8f)));
			}
		}

		// The way out: from District Nine to the port, still moving.
		const FVector3f Nine(4.0f, 0.0f, 0.0f);
		const FVector3f Route[] = {Nine, FVector3f(6.0f, -0.6f, 0.0f), FVector3f(8.0f, 0.6f, 0.0f), FVector3f(11.5f, 0.2f, 0.0f)};
		for (int32 Leg = 0; Leg < 3; ++Leg)
		{
			for (int32 Dash = 0; Dash < 9; ++Dash)
			{
				const float From = (static_cast<float>(Dash) + FMath::Frac(Local * 1.6f)) / 9.0f;
				FVector2f A;
				FVector2f B;
				const FVector3f Start = FMath::Lerp(Route[Leg], Route[Leg + 1], FMath::Min(1.0f, From));
				if (View.Project(Start + FVector3f(0.0f, 0.0f, 0.03f), A) && View.Project(FMath::Lerp(Route[Leg], Route[Leg + 1], FMath::Min(1.0f, From + 0.062f)) + FVector3f(0.0f, 0.0f, 0.03f), B))
				{
					Frame.Line(A, B, 5.0f * Unit, Amber(0.95f * Rise(1.0f, 2.0f, Local) * Fog(Start)));
				}
			}
		}

		// Buildings, far ones first.
		TArray<FStoryBlock> Blocks;
		for (int32 Index = 0; Index < Districts.Num(); ++Index)
		{
			for (int32 Slot = 0; Slot < 9; ++Slot)
			{
				const int32 Seed = Index * 41 + Slot * 5 + 77;
				if (Slot == 4 || Chance(Seed) < 0.12f) continue;
				const FVector3f Corner = Districts[Index].At + FVector3f(static_cast<float>(Slot % 3 - 1) * 0.52f, static_cast<float>(Slot / 3 - 1) * 0.50f, 0.0f);
				const float Half = 0.13f + 0.08f * Chance(Seed + 1);
				const float Deep = 0.13f + 0.08f * Chance(Seed + 2);
				const float Tall = 0.16f + 1.05f * FMath::Pow(Chance(Seed + 3), 2.6f);
				FStoryBlock Block;
				Block.Min = Corner - FVector3f(Half, Deep, 0.0f);
				Block.Max = Corner + FVector3f(Half, Deep, Tall);
				Block.Depth = (Corner - View.Eye) | View.Forward;
				Block.District = Index;
				Block.Seed = Seed;
				Blocks.Add(Block);
			}
		}
		Blocks.Sort([](const FStoryBlock& A, const FStoryBlock& B) { return A.Depth > B.Depth; });
		for (const FStoryBlock& Block : Blocks)
		{
			const FStoryDistrict& District = Districts[Block.District];
			const float Lit = Life(District);
			const float Since = Local - District.Lost;
			const float Wound = Since > 0.0f ? FMath::Exp(-Since * 1.1f) : 0.0f;
			const FVector3f Centre = (Block.Min + Block.Max) * 0.5f;
			const float Clear = Fog(Centre);
			if (Clear <= 0.01f) continue;
			const FLinearColor Ground = StoryTone(0x0C, 0x11, 0x15);
			const auto Face = [&](const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& D, const FLinearColor& Upper, const FLinearColor& Lower, bool bWindows, int32 Side)
			{
				FVector2f P[4];
				if (!View.Project(A, P[0]) || !View.Project(B, P[1]) || !View.Project(C, P[2]) || !View.Project(D, P[3])) return;
				Frame.Quad(P[0], P[1], P[2], P[3], Blend(Ground, Upper, Clear), Blend(Ground, Upper, Clear), Blend(Ground, Lower, Clear), Blend(Ground, Lower, Clear));
				if (!bWindows || Lit < 0.02f) return;
				const int32 Floors = FMath::Clamp(static_cast<int32>((Block.Max.Z - Block.Min.Z) / 0.13f), 1, 7);
				for (int32 Floor = 0; Floor < Floors; ++Floor)
				{
					const int32 Seed = Block.Seed * 13 + Floor * 3 + Side;
					if (Chance(Seed) < 0.30f) continue;
					const float High = (static_cast<float>(Floor) + 0.35f) / static_cast<float>(Floors);
					const float Low = High + 0.24f / static_cast<float>(Floors);
					const float From = 0.10f + 0.35f * Chance(Seed + 1);
					const float To = From + 0.20f + 0.32f * Chance(Seed + 2);
					const auto On = [&P](float U, float V) { return FMath::Lerp(FMath::Lerp(P[0], P[1], U), FMath::Lerp(P[3], P[2], U), V); };
					Frame.Quad(On(From, High), On(To, High), On(To, Low), On(From, Low), Faded(Blend(Amber(), Bone(), Chance(Seed + 5) * 0.8f), Clear * Lit * (0.45f + 0.5f * Chance(Seed + 4))));
				}
			};
			const FLinearColor Wall = Blend(Blend(StoryTone(0x14, 0x1A, 0x1E), StoryTone(0x2B, 0x38, 0x3F), Lit), Alarm(), Wound * 0.20f);
			const FLinearColor Shadow = Blend(StoryTone(0x0D, 0x12, 0x15), StoryTone(0x18, 0x20, 0x25), Lit);
			const FLinearColor Roof = Blend(StoryTone(0x1F, 0x27, 0x2C), StoryTone(0x4C, 0x5D, 0x65), Lit);
			const FVector3f& L = Block.Min;
			const FVector3f& H = Block.Max;
			const bool bWest = View.Eye.X < Centre.X;
			const bool bSouth = View.Eye.Y < Centre.Y;
			const float SideX = bWest ? L.X : H.X;
			const float SideY = bSouth ? L.Y : H.Y;
			Face(FVector3f(SideX, L.Y, H.Z), FVector3f(SideX, H.Y, H.Z), FVector3f(SideX, H.Y, 0.0f), FVector3f(SideX, L.Y, 0.0f), Shadow, Ground, true, 0);
			Face(FVector3f(L.X, SideY, H.Z), FVector3f(H.X, SideY, H.Z), FVector3f(H.X, SideY, 0.0f), FVector3f(L.X, SideY, 0.0f), Wall, Shadow, true, 1);
			Face(FVector3f(L.X, L.Y, H.Z), FVector3f(H.X, L.Y, H.Z), FVector3f(H.X, H.Y, H.Z), FVector3f(L.X, H.Y, H.Z), Roof, Roof, false, 2);
		}

		// The network: a mast in every district and the links between them.
		constexpr float MastHeight = 1.55f;
		for (int32 A = 0; A < Districts.Num(); ++A)
		{
			for (int32 B = A + 1; B < Districts.Num(); ++B)
			{
				if ((Districts[A].At - Districts[B].At).SizeSquared() > 4.5f) continue;
				const float Both = FMath::Min(Life(Districts[A]), Life(Districts[B]));
				const float Clear = FMath::Min(Fog(Districts[A].At), Fog(Districts[B].At));
				const FVector3f Top(0.0f, 0.0f, MastHeight);
				FVector2f From;
				FVector2f To;
				if (Both < 0.02f || !View.Project(Districts[A].At + Top, From) || !View.Project(Districts[B].At + Top, To)) continue;
				Frame.Line(From, To, 1.3f * Unit, Signal(0.42f * Both * Clear));
				const float Beat = FMath::Frac(Local * 0.7f + Chance(A * 57 + B));
				const FVector2f Spot = FMath::Lerp(From, To, Beat);
				Frame.Box(Spot - FVector2f(2.0f, 2.0f) * Unit, Spot + FVector2f(2.0f, 2.0f) * Unit, Bone(0.9f * Both * Clear));
			}
		}
		for (const FStoryDistrict& District : Districts)
		{
			const float Lit = Life(District);
			const float Since = Local - District.Lost;
			const float Clear = Fog(District.At);
			FVector2f Foot;
			FVector2f Head;
			if (!View.Project(District.At, Foot) || !View.Project(District.At + FVector3f(0.0f, 0.0f, MastHeight), Head)) continue;
			Frame.Line(Foot, Head, 1.8f * Unit, Faded(Blend(StoryTone(0x28, 0x32, 0x38), Steel(), Lit), Clear));
			const FLinearColor Lamp = District.bNine ? Amber() : Signal();
			if (Since > -0.55f && Since < 1.8f)
			{
				const float Flash = Since < 0.0f ? 0.8f : FMath::Max(0.0f, 1.0f - Since / 1.8f);
				Frame.Glow(Head, 62.0f * Unit, Alarm(0.55f * Flash * Clear));
				Frame.Glow(Head, 9.0f * Unit, Alarm(Flash * Clear));
			}
			else if (Lit > 0.05f)
			{
				const float Pulse = 0.75f + 0.25f * FMath::Sin(Local * 3.0f + District.At.X);
				Frame.Glow(Head, (District.bNine ? 74.0f : 34.0f) * Unit, Faded(Lamp, 0.42f * Lit * Clear * Pulse));
				Frame.Glow(Head, 7.0f * Unit, Faded(Bone(), Lit * Clear));
			}
		}

		// Its name, once it is the only one left on that side.
		const float Named = Rise(7.2f, 8.2f, Local);
		FVector2f Head;
		if (Named > 0.0f && View.Project(Nine + FVector3f(0.0f, 0.0f, MastHeight), Head))
		{
			const FVector2f Knee = Head + FVector2f(46.0f, -58.0f) * Unit;
			const FVector2f End = Knee + FVector2f(272.0f * Named, 0.0f) * Unit;
			Frame.Box(Knee + FVector2f(-4.0f, -50.0f) * Unit, Knee + FVector2f(280.0f * Named, 36.0f) * Unit, StoryTone(0x06, 0x09, 0x0C, 0.80f * Named));
			Frame.Line(Head + FVector2f(7.0f, -9.0f) * Unit, Knee, 1.6f * Unit, Amber(Named));
			Frame.Line(Knee, End, 1.6f * Unit, Amber(Named));
			Frame.Text(TEXT("DISTRICT NINE"), Knee + FVector2f(4.0f, -42.0f) * Unit, 20.0f * Unit, Bone(Named), 0.0f, 0.0f, true);
			Frame.Text(TEXT("EVACUATION ROUTE OPEN"), Knee + FVector2f(4.0f, 8.0f) * Unit, 12.5f * Unit, Amber(Named), 0.0f, 0.0f, true);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// The squad
	// ---------------------------------------------------------------------------------------------

	void PaintLucian(FAHStoryFrame& Frame, float Local)
	{
		const FLinearColor Fire = StoryTone(0xD0, 0x72, 0x30);
		PaintRuins(Frame, Local, StoryTone(0x1C, 0x20, 0x22), Fire, 0.40f);
		const FStoryBody Body = MakeBody(Frame, Local, StoryTone(0xF2, 0xA8, 0x5E));
		const auto P = [&Body](float X, float Y) { return Body.Origin + FVector2f(X, Y) * Body.Scale; };
		PaintShoulders(Frame, Body, 1.0f);
		PaintPad(Frame, Body, -1.0f, 1.0f);
		PaintPad(Frame, Body, 1.0f, 1.0f);
		PaintRig(Frame, Body, Amber());
		// Collar, helmet, jaw guard, visor.
		const FVector2f Collar[] = {{-0.30f, 0.30f}, {0.30f, 0.30f}, {0.42f, 0.56f}, {0.22f, 0.70f}, {-0.22f, 0.70f}, {-0.42f, 0.56f}};
		PaintBody(Frame, Body, Collar, FVector2f(0.0f, 0.50f));
		const FVector2f Shell[] = {{-0.02f, -0.62f}, {-0.30f, -0.54f}, {-0.46f, -0.28f}, {-0.48f, 0.04f}, {-0.42f, 0.26f}, {-0.22f, 0.40f}, {0.06f, 0.44f}, {0.30f, 0.38f}, {0.44f, 0.22f}, {0.49f, 0.02f}, {0.46f, -0.28f}, {0.28f, -0.54f}};
		PaintBody(Frame, Body, Shell, FVector2f(0.0f, -0.08f));
		const FVector2f Crest[] = {{-0.10f, -0.63f}, {0.14f, -0.63f}, {0.17f, -0.30f}, {-0.09f, -0.30f}};
		PaintBody(Frame, Body, Crest, FVector2f(0.03f, -0.48f), false);
		const FVector2f Visor[] = {{-0.36f, -0.16f}, {0.05f, -0.22f}, {0.44f, -0.15f}, {0.42f, 0.02f}, {0.30f, 0.10f}, {0.06f, 0.06f}, {-0.20f, 0.10f}, {-0.35f, 0.02f}};
		FStoryBody Glass = Body;
		Glass.Top = StoryTone(0x7A, 0x44, 0x1C);
		Glass.Bottom = StoryTone(0x1A, 0x10, 0x0A);
		Glass.RimWidth = 0.05f;
		PaintBody(Frame, Glass, Visor, FVector2f(0.04f, -0.05f), false);
		// The fire moves across the glass.
		const float Slide = 0.10f * FMath::Sin(Local * 0.7f);
		Frame.Quad(P(0.10f + Slide, -0.17f), P(0.26f + Slide, -0.16f), P(0.20f + Slide, 0.02f), P(0.08f + Slide, 0.02f), StoryTone(0xFF, 0xC8, 0x86, 0.75f), StoryTone(0xFF, 0xC8, 0x86, 0.55f), StoryTone(0xD0, 0x72, 0x30, 0.0f), StoryTone(0xD0, 0x72, 0x30, 0.0f));
		const FVector2f Jaw[] = {{-0.24f, 0.16f}, {0.06f, 0.12f}, {0.32f, 0.16f}, {0.26f, 0.36f}, {0.06f, 0.44f}, {-0.16f, 0.38f}};
		PaintBody(Frame, Body, Jaw, FVector2f(0.05f, 0.27f), false);
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			const float X = -0.05f + 0.08f * static_cast<float>(Slot);
			Frame.Line(P(X, 0.21f), P(X, 0.33f), 0.018f * Body.Scale, StoryTone(0x04, 0x05, 0x06));
		}
		PaintAsh(Frame, Local, 70, StoryTone(0xF0, 0xA0, 0x58, 0.75f));
	}

	void PaintMaya(FAHStoryFrame& Frame, float Local)
	{
		PaintRuins(Frame, Local + 20.0f, StoryTone(0x1A, 0x24, 0x29), StoryTone(0x5C, 0x92, 0xA2), 0.44f);
		const FStoryBody Body = MakeBody(Frame, Local, StoryTone(0xA9, 0xDC, 0xE8));
		const auto P = [&Body](float X, float Y) { return Body.Origin + FVector2f(X, Y) * Body.Scale; };
		// The relay set she carries: aerial and pack behind the shoulder.
		FStoryBody Pack = Body;
		Pack.RimWidth = 0.05f;
		const FVector2f Case[] = {{-0.98f, 0.30f}, {-0.58f, 0.24f}, {-0.52f, 1.20f}, {-0.98f, 1.20f}};
		PaintBody(Frame, Pack, Case, FVector2f(-0.76f, 0.74f), false);
		Frame.Line(P(-0.86f, 0.30f), P(-0.95f, -0.86f), 0.020f * Body.Scale, StoryTone(0x12, 0x17, 0x1A));
		Frame.Line(P(-0.85f, 0.30f), P(-0.94f, -0.86f), 0.006f * Body.Scale, Faded(Body.RimColor, 0.8f));
		const float Blink = FMath::Frac(Local * 0.8f) < 0.5f ? 1.0f : 0.15f;
		Frame.Glow(P(-0.95f, -0.87f), 0.16f * Body.Scale, Alarm(0.55f * Blink));
		Frame.Glow(P(-0.95f, -0.87f), 0.035f * Body.Scale, StoryTone(0xFF, 0x9A, 0x86, Blink));
		PaintShoulders(Frame, Body, 0.86f);
		PaintPad(Frame, Body, 1.0f, 0.84f);
		PaintRig(Frame, Body, Signal());
		// Hair tied back, neck, face turned three quarters to the light.
		const FVector2f Knot[] = {{-0.44f, -0.44f}, {-0.62f, -0.34f}, {-0.64f, -0.12f}, {-0.50f, 0.00f}, {-0.36f, -0.12f}};
		PaintBody(Frame, Body, Knot, FVector2f(-0.51f, -0.24f));
		const FVector2f Neck[] = {{-0.18f, 0.16f}, {0.17f, 0.18f}, {0.20f, 0.52f}, {0.02f, 0.66f}, {-0.22f, 0.52f}};
		PaintBody(Frame, Body, Neck, FVector2f(0.0f, 0.42f));
		const FVector2f Face[] = {{-0.02f, -0.58f}, {-0.26f, -0.48f}, {-0.36f, -0.20f}, {-0.30f, 0.06f}, {-0.14f, 0.26f}, {0.06f, 0.36f}, {0.20f, 0.32f}, {0.28f, 0.16f}, {0.335f, 0.04f}, {0.31f, -0.05f}, {0.34f, -0.18f}, {0.28f, -0.42f}, {0.16f, -0.54f}};
		PaintBody(Frame, Body, Face, FVector2f(-0.02f, -0.10f));
		FStoryBody Hair = Body;
		Hair.Top = StoryTone(0x10, 0x15, 0x18);
		Hair.Bottom = StoryTone(0x06, 0x08, 0x0A);
		const FVector2f Crown[] = {{0.30f, -0.36f}, {0.20f, -0.58f}, {-0.04f, -0.66f}, {-0.30f, -0.58f}, {-0.45f, -0.34f}, {-0.45f, -0.08f}, {-0.33f, 0.08f}, {-0.25f, -0.10f}, {-0.16f, -0.32f}, {0.08f, -0.44f}};
		PaintBody(Frame, Hair, Crown, FVector2f(-0.24f, -0.40f));
		// Headset.
		const FVector2f Cup[] = {{-0.30f, -0.16f}, {-0.15f, -0.18f}, {-0.12f, 0.02f}, {-0.22f, 0.10f}, {-0.33f, 0.02f}};
		PaintBody(Frame, Body, Cup, FVector2f(-0.22f, -0.04f));
		Frame.Line(P(-0.20f, 0.04f), P(-0.02f, 0.24f), 0.020f * Body.Scale, StoryTone(0x20, 0x28, 0x2C));
		Frame.Line(P(-0.02f, 0.24f), P(0.17f, 0.22f), 0.020f * Body.Scale, StoryTone(0x20, 0x28, 0x2C));
		Frame.Glow(P(-0.22f, -0.04f), 0.055f * Body.Scale, Signal(0.9f));
		PaintAsh(Frame, Local + 9.0f, 55, StoryTone(0xB8, 0xD8, 0xE0, 0.55f));
	}

	void PaintSael(FAHStoryFrame& Frame, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x06, 0x08, 0x0C), StoryTone(0x10, 0x18, 0x1F));
		PaintStars(Frame, Local + 30.0f, 200, Frame.Size.Y, 0.0015f);
		// Erebus below the window of the bridge.
		const FVector2f Below(Frame.Size.X * 0.42f, Frame.Size.Y * 2.32f);
		for (int32 Index = 0; Index < 72; ++Index)
		{
			const auto Limb = [&](int32 Step, float Out) { const float Angle = StoryTau * FMath::Lerp(0.62f, 0.90f, static_cast<float>(Step) / 72.0f); return Below + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Frame.Size.Y * 1.62f * Out; };
			const auto Sunlit = [](int32 Step) { return Rise(0.15f, 1.0f, static_cast<float>(Step) / 72.0f); };
			const FLinearColor AirA = StoryTone(0xC8, 0xB8, 0x98, 0.15f + 0.75f * Sunlit(Index));
			const FLinearColor AirB = StoryTone(0xC8, 0xB8, 0x98, 0.15f + 0.75f * Sunlit(Index + 1));
			Frame.Quad(Limb(Index, 1.0f), Limb(Index + 1, 1.0f), Limb(Index + 1, 1.035f), Limb(Index, 1.035f), AirA, AirB, Faded(AirB, 0.0f), Faded(AirA, 0.0f));
			const FLinearColor SoilA = Blend(StoryTone(0x12, 0x17, 0x1A), StoryTone(0x7A, 0x66, 0x4C), Sunlit(Index));
			const FLinearColor SoilB = Blend(StoryTone(0x12, 0x17, 0x1A), StoryTone(0x7A, 0x66, 0x4C), Sunlit(Index + 1));
			Frame.Quad(Limb(Index, 1.0f), Limb(Index + 1, 1.0f), Limb(Index + 1, 0.72f), Limb(Index, 0.72f), SoilA, SoilB, StoryTone(0x0A, 0x0E, 0x11), StoryTone(0x0A, 0x0E, 0x11));
		}
		struct FBerth { float X; float Y; float Length; };
		const FBerth Berths[] = {{0.52f, 0.16f, 110.0f}, {0.09f, 0.22f, 170.0f}, {0.50f, 0.34f, 250.0f}};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			PaintShip(Frame, FVector2f(Frame.Size.X * Berths[Index].X - Local * Berths[Index].Length * 0.045f * Unit, Frame.Size.Y * Berths[Index].Y), Berths[Index].Length * Unit,
				StoryTone(0x30, 0x3A, 0x42), StoryTone(0xD8, 0xD0, 0xBC), 0.9f, 1.0f);
		}
		const FStoryBody Body = MakeBody(Frame, Local, StoryTone(0xF0, 0xDC, 0xB4));
		const auto P = [&Body](float X, float Y) { return Body.Origin + FVector2f(X, Y) * Body.Scale; };
		PaintShoulders(Frame, Body, 0.96f);
		// Dress coat: high collar, boards, a row of ribbons.
		FStoryBody Board = Body;
		Board.RimWidth = 0.04f;
		for (const float Side : {-1.0f, 1.0f})
		{
			const FVector2f Plank[] = {{Side * 0.46f, 0.52f}, {Side * 0.90f, 0.66f}, {Side * 0.94f, 0.76f}, {Side * 0.50f, 0.64f}};
			PaintBody(Frame, Board, Plank, FVector2f(Side * 0.70f, 0.645f), false);
			for (int32 Bar = 0; Bar < 3; ++Bar)
			{
				const float X = Side * (0.62f + 0.09f * static_cast<float>(Bar));
				Frame.Line(P(X, 0.590f + 0.028f * static_cast<float>(Bar)), P(X + Side * 0.012f, 0.660f + 0.028f * static_cast<float>(Bar)), 0.026f * Body.Scale, Amber());
			}
		}
		Frame.Line(P(0.0f, 0.72f), P(0.0f, 1.80f), 0.012f * Body.Scale, StoryTone(0x04, 0x05, 0x06));
		for (int32 Ribbon = 0; Ribbon < 6; ++Ribbon)
		{
			const float X = 0.34f + 0.115f * static_cast<float>(Ribbon % 3);
			const float Y = 0.98f + 0.075f * static_cast<float>(Ribbon / 3);
			const FLinearColor Tones[] = {Alarm(0.85f), Steel(0.85f), Amber(0.85f), Bone(0.8f), Signal(0.8f), Alarm(0.7f)};
			Frame.Box(P(X, Y), P(X + 0.100f, Y + 0.050f), Tones[Ribbon]);
		}
		const FVector2f Neck[] = {{-0.20f, 0.10f}, {0.20f, 0.10f}, {0.24f, 0.50f}, {-0.24f, 0.50f}};
		PaintBody(Frame, Body, Neck, FVector2f(0.0f, 0.32f), false);
		const FVector2f Collar[] = {{-0.31f, 0.30f}, {-0.05f, 0.44f}, {0.05f, 0.44f}, {0.31f, 0.30f}, {0.38f, 0.56f}, {0.10f, 0.80f}, {-0.10f, 0.80f}, {-0.38f, 0.56f}};
		PaintBody(Frame, Body, Collar, FVector2f(0.0f, 0.58f), false);
		const FVector2f Face[] = {{-0.30f, -0.34f}, {-0.35f, -0.12f}, {-0.31f, 0.10f}, {-0.20f, 0.27f}, {-0.04f, 0.37f}, {0.12f, 0.36f}, {0.25f, 0.24f}, {0.32f, 0.08f}, {0.355f, -0.02f}, {0.33f, -0.12f}, {0.34f, -0.34f}};
		PaintBody(Frame, Body, Face, FVector2f(0.0f, -0.02f));
		// Peaked cap.
		const FVector2f Cap[] = {{-0.40f, -0.44f}, {-0.47f, -0.55f}, {-0.32f, -0.66f}, {0.04f, -0.70f}, {0.36f, -0.65f}, {0.50f, -0.55f}, {0.42f, -0.42f}, {0.36f, -0.32f}, {-0.36f, -0.32f}};
		FStoryBody Crown = Body;
		Crown.Top = StoryTone(0x9C, 0x98, 0x8C);
		Crown.Bottom = StoryTone(0x46, 0x47, 0x45);
		PaintBody(Frame, Crown, Cap, FVector2f(0.0f, -0.50f));
		FStoryBody Band = Body;
		Band.Top = StoryTone(0x06, 0x08, 0x0A);
		const FVector2f Strip[] = {{-0.37f, -0.42f}, {0.40f, -0.42f}, {0.37f, -0.27f}, {-0.35f, -0.27f}};
		PaintBody(Frame, Band, Strip, FVector2f(0.0f, -0.34f), false);
		const FVector2f Peak[] = {{-0.24f, -0.28f}, {0.38f, -0.29f}, {0.50f, -0.18f}, {0.30f, -0.155f}, {-0.02f, -0.17f}};
		PaintBody(Frame, Board, Peak, FVector2f(0.18f, -0.23f), false);
		const FVector2f Badge = P(0.06f, -0.36f);
		const float Pin = 0.045f * Body.Scale;
		Frame.Quad(Badge + FVector2f(0.0f, -Pin), Badge + FVector2f(Pin * 0.75f, 0.0f), Badge + FVector2f(0.0f, Pin), Badge + FVector2f(-Pin * 0.75f, 0.0f), Amber());
	}

	void PaintIvo(FAHStoryFrame& Frame, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		PaintRuins(Frame, Local + 44.0f, StoryTone(0x20, 0x20, 0x1E), StoryTone(0xB8, 0x7C, 0x40), 0.62f);
		PaintManticore(Frame, FVector2f(Frame.Size.X * 0.73f - Rise(0.0f, 7.0f, Local) * 60.0f * Unit, Frame.Size.Y * 0.815f + FMath::Sin(Local * 7.0f) * 1.2f * Unit), Frame.Size.Y * 0.27f, Local);
		const FStoryBody Body = MakeBody(Frame, Local, StoryTone(0xF0, 0xBE, 0x80));
		const auto P = [&Body](float X, float Y) { return Body.Origin + FVector2f(X, Y) * Body.Scale; };
		PaintShoulders(Frame, Body, 0.98f);
		const auto Strap = [&](float Side)
		{
			Frame.Quad(P(Side * 0.34f, 0.56f), P(Side * 0.50f, 0.60f), P(Side * 0.20f, 1.40f), P(Side * 0.05f, 1.40f), StoryTone(0x05, 0x07, 0x08));
			Frame.Line(P(Side * 0.50f, 0.60f), P(Side * 0.20f, 1.40f), 1.6f, Faded(Body.RimColor, 0.35f));
		};
		Strap(-1.0f);
		Strap(1.0f);
		const FVector2f Buckle = P(0.0f, 1.42f);
		Frame.Glow(Buckle, 0.13f * Body.Scale, StoryTone(0x5A, 0x60, 0x62));
		const FVector2f Neck[] = {{-0.20f, 0.14f}, {0.20f, 0.14f}, {0.28f, 0.54f}, {0.0f, 0.68f}, {-0.28f, 0.54f}};
		PaintBody(Frame, Body, Neck, FVector2f(0.0f, 0.38f));
		const FVector2f Face[] = {{-0.28f, -0.30f}, {-0.31f, 0.06f}, {-0.20f, 0.27f}, {-0.02f, 0.37f}, {0.14f, 0.35f}, {0.26f, 0.23f}, {0.315f, 0.06f}, {0.345f, -0.04f}, {0.31f, -0.13f}, {0.31f, -0.30f}};
		PaintBody(Frame, Body, Face, FVector2f(0.0f, 0.0f));
		// Crew helmet with ear shells, goggles pushed up on it, and a boom microphone.
		const FVector2f Dome[] = {{0.38f, -0.20f}, {0.36f, -0.46f}, {0.18f, -0.64f}, {-0.06f, -0.68f}, {-0.30f, -0.58f}, {-0.44f, -0.34f}, {-0.45f, -0.06f}, {-0.30f, -0.12f}, {-0.16f, -0.22f}, {0.12f, -0.24f}};
		PaintBody(Frame, Body, Dome, FVector2f(-0.04f, -0.40f));
		const FVector2f Shell[] = {{-0.38f, -0.24f}, {-0.16f, -0.24f}, {-0.10f, -0.04f}, {-0.16f, 0.16f}, {-0.34f, 0.18f}, {-0.42f, 0.00f}};
		PaintBody(Frame, Body, Shell, FVector2f(-0.26f, -0.03f));
		FStoryBody Glass = Body;
		Glass.Top = StoryTone(0x6E, 0x52, 0x30);
		Glass.Bottom = StoryTone(0x1C, 0x16, 0x10);
		Glass.RimWidth = 0.04f;
		const FVector2f Goggles[] = {{-0.12f, -0.50f}, {0.33f, -0.48f}, {0.37f, -0.32f}, {0.20f, -0.27f}, {-0.08f, -0.30f}};
		PaintBody(Frame, Glass, Goggles, FVector2f(0.13f, -0.38f), false);
		Frame.Line(P(-0.24f, 0.10f), P(-0.04f, 0.26f), 0.022f * Body.Scale, StoryTone(0x1C, 0x20, 0x22));
		Frame.Line(P(-0.04f, 0.26f), P(0.16f, 0.245f), 0.022f * Body.Scale, StoryTone(0x1C, 0x20, 0x22));
		Frame.Glow(P(0.17f, 0.245f), 0.040f * Body.Scale, StoryTone(0x40, 0x46, 0x48));
		PaintAsh(Frame, Local + 17.0f, 80, StoryTone(0xE0, 0xB8, 0x88, 0.55f));
	}

	// ---------------------------------------------------------------------------------------------
	// What lies over the level in the last scene: the blast, then eyes that close
	// ---------------------------------------------------------------------------------------------

	void PaintFall(FAHStoryFrame& Frame, float Local)
	{
		const float Flash = Local < 0.08f ? 1.0f : FMath::Exp(-(Local - 0.08f) * 2.6f);
		if (Flash > 0.01f)
		{
			Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0xFF, 0xEC, 0xCC, Flash));
		}
		// Blood drains from the picture, two heavy blinks, dark.
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 0.45f * Rise(1.2f, 4.8f, Local)));
		float Shut = 0.0f;
		const auto Blink = [&Shut, Local](float At, float Hold, float Depth)
		{
			Shut = FMath::Max(Shut, Depth * Rise(At, At + 0.35f, Local) * (1.0f - Rise(At + 0.35f + Hold, At + 1.0f + Hold, Local)));
		};
		Blink(1.9f, 0.10f, 0.80f);
		Blink(3.4f, 0.25f, 0.95f);
		Shut = FMath::Max(Shut, Rise(5.0f, 6.0f, Local));
		PaintLids(Frame, Shut);
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, Rise(5.7f, 6.1f, Local)));
	}

	void PaintSquadText(FAHStoryFrame& Frame, const FAHStoryScene& Scene, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		const float Left = Frame.Size.X * 0.565f;
		// The words need a quiet ground whatever burns behind them.
		Frame.Quad(FVector2f(Frame.Size.X * 0.40f, 0.0f), FVector2f(Frame.Size.X * 0.66f, 0.0f), FVector2f(Frame.Size.X * 0.66f, Frame.Size.Y), FVector2f(Frame.Size.X * 0.40f, Frame.Size.Y),
			StoryNone, FLinearColor(0.0f, 0.0f, 0.0f, 0.62f), FLinearColor(0.0f, 0.0f, 0.0f, 0.62f), StoryNone);
		Frame.Box(FVector2f(Frame.Size.X * 0.66f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 0.62f));

		const float Name = Rise(0.35f, 1.0f, Local);
		const float Note = Rise(Scene.SecondAt, Scene.SecondAt + 0.8f, Local);
		const float Slide = (1.0f - Name) * 26.0f * Unit;
		const float Y = Frame.Size.Y * 0.385f;
		Frame.Text(Scene.Heading, FVector2f(Left + Slide, Y), 14.0f * Unit, Amber(Name), 0.0f, 0.0f, true);
		Frame.Text(Scene.First, FVector2f(Left + Slide, Y + 30.0f * Unit), 42.0f * Unit, Bone(Name), Frame.Size.X * 0.41f, 0.0f, true);
		const float Under = Y + 112.0f * Unit;
		Frame.Line(FVector2f(Left, Under), FVector2f(Left + 430.0f * Unit * Rise(0.6f, 1.6f, Local), Under), 2.4f * Unit, Amber(0.9f), Amber(0.0f));
		Frame.Text(Scene.Second, FVector2f(Left, Under + 24.0f * Unit), 21.0f * Unit, Steel(Note), Frame.Size.X * 0.355f);
	}

	void PaintCaption(FAHStoryFrame& Frame, const FAHStoryScene& Scene, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		const float Left = Frame.Size.X * 0.070f;
		const bool bFall = Scene.Picture == EAHStoryPicture::Fall;
		const float FirstAt = bFall ? 1.7f : 0.7f;
		const float First = Rise(FirstAt, FirstAt + 0.8f, Local);
		const float Second = Rise(Scene.SecondAt, Scene.SecondAt + 0.8f, Local);
		if (!bFall)
		{
			Frame.Fade(FVector2f(0.0f, Frame.Size.Y * 0.56f), FVector2f(Frame.Size.X, Frame.Size.Y), StoryNone, FLinearColor(0.0f, 0.0f, 0.0f, 0.86f));
		}
		const float Y = Frame.Size.Y * 0.745f;
		if (Scene.Heading[0] != 0)
		{
			Frame.Box(FVector2f(Left, Y + 4.0f * Unit), FVector2f(Left + 34.0f * Unit * First, Y + 7.0f * Unit), Amber(First));
			Frame.Text(Scene.Heading, FVector2f(Left + 48.0f * Unit, Y - 6.0f * Unit), 14.0f * Unit, Amber(First), 0.0f, 0.0f, true);
		}
		Frame.Text(Scene.First, FVector2f(Left, Y + (26.0f + 10.0f * (1.0f - First)) * Unit), 31.0f * Unit, Bone(First), Frame.Size.X * 0.86f);
		if (Scene.Second[0] != 0)
		{
			Frame.Text(Scene.Second, FVector2f(Left, Y + (82.0f + 10.0f * (1.0f - Second)) * Unit), 21.0f * Unit, Steel(Second), Frame.Size.X * 0.86f);
		}
	}
}

void PaintPicture(FAHStoryFrame& Frame, int32 Scene, float Local, const FString& NextHint, const FString& SkipHint)
{
	Frame.Vertices.Reset();
	Frame.Indices.Reset();
	Frame.Texts.Reset();
	const TConstArrayView<FAHStoryScene> Scenes = AHOpeningStory::GetScenes();
	if (Scene < 0 || Scene >= Scenes.Num())
	{
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, StoryBlack);
		return;
	}
	const FAHStoryScene& Now = Scenes[Scene];
	bool bSquad = false;
	switch (Now.Picture)
	{
	case EAHStoryPicture::Colony: PaintColony(Frame, Local); break;
	case EAHStoryPicture::Network: PaintNetwork(Frame, Local); break;
	case EAHStoryPicture::Lucian: PaintLucian(Frame, Local); bSquad = true; break;
	case EAHStoryPicture::Maya: PaintMaya(Frame, Local); bSquad = true; break;
	case EAHStoryPicture::Sael: PaintSael(Frame, Local); bSquad = true; break;
	case EAHStoryPicture::Ivo: PaintIvo(Frame, Local); bSquad = true; break;
	case EAHStoryPicture::Fall: PaintFall(Frame, Local); break;
	default: break;
	}
	if (bSquad)
	{
		PaintSquadText(Frame, Now, Local);
	}
	else
	{
		PaintCaption(Frame, Now, Local);
	}

	// Every scene opens from black and closes to it; the last one starts with the blast.
	const float Open = Now.Picture == EAHStoryPicture::Fall ? 1.0f : Rise(0.0f, Scene == 0 ? 1.6f : 0.55f, Local);
	const float Close = 1.0f - Rise(Now.Length - 0.55f, Now.Length - 0.05f, Local);
	const float Dark = 1.0f - FMath::Min(Open, Close);
	Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, Dark));
	for (FAHStoryText& Text : Frame.Texts)
	{
		Text.Color.A *= FMath::Min(Open, Close);
	}

	// Film bars, how far along the story is, and the way out of it.
	const float Unit = Frame.Size.Y / 1080.0f;
	const float Bar = Frame.Size.Y * 0.082f;
	Frame.Box(FVector2f(0.0f, 0.0f), FVector2f(Frame.Size.X, Bar), StoryBlack);
	Frame.Box(FVector2f(0.0f, Frame.Size.Y - Bar), Frame.Size, StoryBlack);
	const float Left = Frame.Size.X * 0.070f;
	const float Base = Frame.Size.Y - Bar * 0.5f;
	for (int32 Index = 0; Index < Scenes.Num(); ++Index)
	{
		const float X = Left + static_cast<float>(Index) * 40.0f * Unit;
		const FVector2f Min(X, Base - 1.5f * Unit);
		const FVector2f Max(X + 32.0f * Unit, Base + 1.5f * Unit);
		Frame.Box(Min, Max, Steel(0.28f));
		const float Done = Index < Scene ? 1.0f : Index > Scene ? 0.0f : FMath::Clamp(Local / Now.Length, 0.0f, 1.0f);
		if (Done > 0.0f)
		{
			Frame.Box(Min, FVector2f(FMath::Lerp(Min.X, Max.X, Done), Max.Y), Amber(0.95f));
		}
	}
	const float Right = Frame.Size.X * StoryHintsRight;
	Frame.Text(SkipHint, FVector2f(Right, Base - 10.0f * Unit), 13.0f * Unit, Steel(0.90f), 0.0f, 1.0f, true);
	Frame.Text(NextHint, FVector2f(Right - StoryHintsApart * Unit, Base - 10.0f * Unit), 13.0f * Unit, Steel(0.62f), 0.0f, 1.0f, true);
}
}

// -------------------------------------------------------------------------------------------------

void FAHStoryFrame::Quad(const FVector2f& A, const FVector2f& B, const FVector2f& C, const FVector2f& D,
	const FLinearColor& ColorA, const FLinearColor& ColorB, const FLinearColor& ColorC, const FLinearColor& ColorD)
{
	const uint32 First = static_cast<uint32>(Vertices.Num());
	Vertices.Add({A, ColorA});
	Vertices.Add({B, ColorB});
	Vertices.Add({C, ColorC});
	Vertices.Add({D, ColorD});
	Indices.Append({First, First + 1, First + 2, First, First + 2, First + 3});
}

void FAHStoryFrame::Quad(const FVector2f& A, const FVector2f& B, const FVector2f& C, const FVector2f& D, const FLinearColor& Color)
{
	Quad(A, B, C, D, Color, Color, Color, Color);
}

void FAHStoryFrame::Box(const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color)
{
	if (Color.A > 0.002f)
	{
		Quad(Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y), Color);
	}
}

void FAHStoryFrame::Fade(const FVector2f& Min, const FVector2f& Max, const FLinearColor& Top, const FLinearColor& Bottom)
{
	Quad(Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y), Top, Top, Bottom, Bottom);
}

void FAHStoryFrame::Line(const FVector2f& From, const FVector2f& To, float Thickness, const FLinearColor& FromColor, const FLinearColor& ToColor)
{
	if (FromColor.A <= 0.002f && ToColor.A <= 0.002f)
	{
		return;
	}
	const FVector2f Along = (To - From).GetSafeNormal();
	const FVector2f Side(-Along.Y, Along.X);
	const FVector2f In = Side * FMath::Max(0.0f, Thickness * 0.5f - 0.5f);
	const FVector2f Out = Side * (Thickness * 0.5f + 0.6f);
	Quad(From + In, To + In, To - In, From - In, FromColor, ToColor, ToColor, FromColor);
	Quad(From + Out, To + Out, To + In, From + In, AHStoryArt::Faded(FromColor, 0.0f), AHStoryArt::Faded(ToColor, 0.0f), ToColor, FromColor);
	Quad(From - In, To - In, To - Out, From - Out, FromColor, ToColor, AHStoryArt::Faded(ToColor, 0.0f), AHStoryArt::Faded(FromColor, 0.0f));
}

void FAHStoryFrame::Glow(const FVector2f& Centre, float Radius, const FLinearColor& Color, float Flat)
{
	if (Color.A <= 0.004f || Radius <= 0.0f)
	{
		return;
	}
	// Three rings approach a round falloff; a single one shows its spokes.
	const int32 Spokes = Radius > 60.0f ? 40 : 14;
	const float Reach[] = {0.30f, 0.62f, 1.0f};
	const float Bright[] = {0.66f, 0.20f, 0.0f};
	const uint32 First = static_cast<uint32>(Vertices.Num());
	Vertices.Add({Centre, Color});
	for (int32 Ring = 0; Ring < 3; ++Ring)
	{
		for (int32 Spoke = 0; Spoke < Spokes; ++Spoke)
		{
			const float Angle = AHStoryArt::StoryTau * static_cast<float>(Spoke) / static_cast<float>(Spokes);
			Vertices.Add({Centre + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle) * Flat) * (Radius * Reach[Ring]), AHStoryArt::Faded(Color, Bright[Ring])});
		}
	}
	const uint32 Count = static_cast<uint32>(Spokes);
	for (uint32 Spoke = 0; Spoke < Count; ++Spoke)
	{
		const uint32 Next = (Spoke + 1) % Count;
		Indices.Append({First, First + 1 + Spoke, First + 1 + Next});
		for (uint32 Ring = 0; Ring < 2; ++Ring)
		{
			const uint32 A = First + 1 + Ring * Count + Spoke;
			const uint32 B = First + 1 + Ring * Count + Next;
			Indices.Append({A, A + Count, B, B, A + Count, B + Count});
		}
	}
}

void FAHStoryFrame::Text(const FString& Value, const FVector2f& At, float FontSize, const FLinearColor& Color, float Width, float Align, bool bBold)
{
	if (Color.A <= 0.01f)
	{
		return;
	}
	FAHStoryText Entry;
	Entry.Value = Value;
	Entry.At = At;
	Entry.Size = FontSize;
	Entry.Width = Width;
	Entry.Align = Align;
	Entry.Color = Color;
	Entry.bBold = bBold;
	Texts.Add(Entry);
}

void AHStoryPainter::Paint(FAHStoryFrame& Frame, int32 Scene, float Local, const FString& NextHint, const FString& SkipHint)
{
	AHStoryArt::PaintPicture(Frame, Scene, Local, NextHint, SkipHint);
}

bool AHStoryPainter::IsOnSkip(const FVector2f& ScreenSize, const FVector2f& At)
{
	const float Unit = ScreenSize.Y / 1080.0f;
	return At.X > ScreenSize.X * AHStoryArt::StoryHintsRight - (AHStoryArt::StoryHintsApart - 20.0f) * Unit && At.Y > ScreenSize.Y * 0.86f;
}
