#include "Gameplay/Story/AHEndScenePainter.h"

#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Story/AHStoryShapes.h"

// A name of its own: unity builds merge files.
namespace AHEndArt
{
using namespace AHStoryArt;
namespace
{
	const FLinearColor NightTop = StoryTone(0x20, 0x26, 0x2A);
	const FLinearColor NightFoot = StoryTone(0x07, 0x09, 0x0B);

	// ---------------------------------------------------------------------------------------------
	// People, full length
	// ---------------------------------------------------------------------------------------------

	struct FEndPerson
	{
		/** The ground under the hips. */
		FVector2f Feet;
		float Tall = 200.0f;
		/** 1 looks to the right, -1 to the left. */
		float Facing = 1.0f;
		/** How far the walk has come, in radians, and how wide it is: 0 stands, 1 walks, 1.7 runs. */
		float Walk = 0.0f;
		float Stride = 0.0f;
		float Lean = 0.0f;
		float Wide = 1.0f;
		bool bSoldier = false;
		bool bRifle = false;
		bool bCoat = false;
		bool bBag = false;
		FVector2f Light = FVector2f(0.8f, -0.4f);
		FLinearColor Rim;
		FLinearColor Top = NightTop;
		FLinearColor Bottom = NightFoot;
	};

	/** The ground one full walk covers, as a part of the height, so that no foot slides. */
	float PaceOf(float Stride) { return 4.0f * 0.49f * FMath::Sin(0.40f * Stride); }

	/** The parts of one figure, in units of its height, with the hips at the origin. */
	struct FEndFigure
	{
		struct FPart { int32 First = 0; int32 Count = 0; FVector2f Middle; };
		TArray<FVector2f> Points;
		TArray<FPart> Parts;

		void Add(TConstArrayView<FVector2f> Shape, const FVector2f& Middle)
		{
			FPart Part;
			Part.First = Points.Num();
			Part.Count = Shape.Num();
			Part.Middle = Middle;
			for (const FVector2f& Point : Shape) Points.Add(Point);
			Parts.Add(Part);
		}

		/** Arm or leg: round at both ends. */
		void Limb(const FVector2f& From, const FVector2f& To, float FromWide, float ToWide)
		{
			const FVector2f Along = (To - From).GetSafeNormal();
			const FVector2f Side(-Along.Y, Along.X);
			const FVector2f Shape[] = {
				From + Side * FromWide, From + (Side * 0.7f - Along * 0.7f) * FromWide, From - Along * FromWide, From - (Side * 0.7f + Along * 0.7f) * FromWide, From - Side * FromWide,
				To - Side * ToWide, To + (Along * 0.7f - Side * 0.7f) * ToWide, To + Along * ToWide, To + (Side * 0.7f + Along * 0.7f) * ToWide, To + Side * ToWide};
			Add(Shape, (From + To) * 0.5f);
		}

		void Oval(const FVector2f& Centre, float Wide, float High)
		{
			FVector2f Round[14];
			for (int32 Index = 0; Index < 14; ++Index)
			{
				const float Angle = StoryTau * static_cast<float>(Index) / 14.0f;
				Round[Index] = Centre + FVector2f(FMath::Cos(Angle) * Wide, FMath::Sin(Angle) * High);
			}
			Add(Round, Centre);
		}
	};

	/**
	 * First every part in the colour of the light and pushed towards it, then every part in the dark
	 * colour on top. What stays lit is the edge of the whole figure and not of each limb.
	 */
	void PaintFigure(FAHStoryFrame& Frame, const FEndFigure& Figure, const FEndPerson& Person, const FVector2f& Hips, float Lit)
	{
		const FVector2f Light = Person.Light.GetSafeNormal();
		const auto Pass = [&](const FVector2f& Push, const FLinearColor& High, const FLinearColor& Low)
		{
			const float Soft = 1.1f / Person.Tall;
			// Shaded from the head to the feet, not part by part.
			const auto Shade = [&High, &Low](const FVector2f& Point) { return Blend(High, Low, FMath::Clamp((Point.Y + 0.48f) / 1.0f, 0.0f, 1.0f)); };
			const auto At = [&](const FVector2f& Point) { return Hips + (Point + Push) * Person.Tall; };
			for (const FEndFigure::FPart& Part : Figure.Parts)
			{
				const uint32 First = static_cast<uint32>(Frame.Vertices.Num());
				const uint32 Count = static_cast<uint32>(Part.Count);
				Frame.Vertices.Add({At(Part.Middle), Shade(Part.Middle)});
				for (int32 Index = 0; Index < Part.Count; ++Index)
				{
					const FVector2f Point = Figure.Points[Part.First + Index];
					const FVector2f Along = Figure.Points[Part.First + (Index + 1) % Part.Count] - Figure.Points[Part.First + (Index + Part.Count - 1) % Part.Count];
					FVector2f Normal = FVector2f(Along.Y, -Along.X).GetSafeNormal();
					if ((Normal | (Point - Part.Middle)) < 0.0f) Normal = Normal * -1.0f;
					Frame.Vertices.Add({At(Point), Shade(Point)});
					Frame.Vertices.Add({At(Point + Normal * Soft), Faded(Shade(Point), 0.0f)});
				}
				for (uint32 Index = 0; Index < Count; ++Index)
				{
					const uint32 Here = First + 1 + Index * 2;
					const uint32 Next = First + 1 + ((Index + 1) % Count) * 2;
					Frame.Indices.Append({First, Here, Next, Here, Here + 1, Next, Next, Here + 1, Next + 1});
				}
			}
		};
		const FLinearColor Edge = Blend(Person.Top, FLinearColor(Person.Rim.R, Person.Rim.G, Person.Rim.B, 1.0f), Person.Rim.A * Lit);
		// A bright line, and a weaker one inside it that lets the edge fall off.
		Pass(Light * 0.013f, Edge, Blend(Edge, Person.Bottom, 0.35f));
		Pass(Light * 0.0045f, Blend(Edge, Person.Top, 0.62f), Blend(Edge, Person.Bottom, 0.75f));
		Pass(Light * -0.004f, Person.Top, Person.Bottom);
	}

	/** From the side, walking or standing. */
	void PaintPerson(FAHStoryFrame& Frame, const FEndPerson& Person)
	{
		constexpr float Thigh = 0.245f;
		constexpr float Shin = 0.245f;
		constexpr float Sole = 0.030f;
		struct FLeg { FVector2f Knee; FVector2f Ankle; float Tilt = 0.0f; };
		const auto Leg = [&Person](float Phase, bool bNear)
		{
			FLeg Out;
			const float Hip = 0.40f * Person.Stride * FMath::Sin(Phase) + 0.13f * (bNear ? 1.0f : -1.0f) * FMath::Max(0.0f, 1.0f - Person.Stride * 2.0f);
			const float Bend = 0.05f + 0.80f * Person.Stride * FMath::Pow(FMath::Max(0.0f, FMath::Cos(Phase + 0.45f)), 1.4f);
			Out.Knee = FVector2f(FMath::Sin(Hip) * Thigh, FMath::Cos(Hip) * Thigh);
			Out.Ankle = Out.Knee + FVector2f(FMath::Sin(Hip - Bend) * Shin, FMath::Cos(Hip - Bend) * Shin);
			Out.Tilt = FMath::Min(0.0f, Hip - Bend) * 0.75f * FMath::Min(1.0f, Person.Stride * 2.0f);
			return Out;
		};
		const FLeg Near = Leg(Person.Walk, true);
		const FLeg Far = Leg(Person.Walk + 0.5f * StoryTau, false);
		const FVector2f Hips = Person.Feet - FVector2f(0.0f, (FMath::Max(Near.Ankle.Y, Far.Ankle.Y) + Sole) * Person.Tall);

		const float F = Person.Facing;
		const float W = Person.Wide;
		const float LeanSin = FMath::Sin(Person.Lean);
		// Leans from the hips.
		const auto P = [F, LeanSin](float X, float Y) { return FVector2f((X - Y * LeanSin) * F, Y); };
		const auto Turned = [F](const FVector2f& Point) { return FVector2f(Point.X * F, Point.Y); };
		const auto AddLeg = [&](FEndFigure& Figure, const FLeg& Which)
		{
			const float Thick = Person.bSoldier ? 1.14f : 1.0f;
			Figure.Limb(FVector2f(0.0f, -0.010f), Turned(Which.Knee), 0.060f * W * Thick, 0.038f * Thick);
			// The calf is behind the bone.
			const FVector2f Calf = Which.Knee + (Which.Ankle - Which.Knee) * 0.34f + FVector2f(-0.008f, 0.0f);
			Figure.Limb(Turned(Which.Knee), Turned(Calf), 0.037f * Thick, 0.038f * Thick);
			Figure.Limb(Turned(Calf), Turned(Which.Ankle), 0.038f * Thick, 0.023f * Thick);
			const float TiltSin = FMath::Sin(Which.Tilt);
			const float TiltCos = FMath::Cos(Which.Tilt);
			const auto Foot = [&](float X, float Y) { return Turned(Which.Ankle + FVector2f(X * TiltCos + Y * TiltSin, Y * TiltCos - X * TiltSin)); };
			const float High = Person.bSoldier ? -0.055f : -0.020f;
			const FVector2f Boot[] = {Foot(-0.030f, High), Foot(0.028f, High), Foot(0.046f, -0.008f), Foot(0.092f, 0.010f), Foot(0.096f, Sole), Foot(-0.036f, Sole)};
			Figure.Add(Boot, Foot(0.018f, 0.005f));
		};
		const float Swing = 0.34f * Person.Stride * FMath::Sin(Person.Walk);
		const FVector2f Shoulder = P(0.0f, -0.280f);
		const auto AddArm = [&](FEndFigure& Figure, float Angle)
		{
			const float Elbow = 0.30f + 0.75f * FMath::Max(0.0f, Person.Stride - 0.7f);
			const FVector2f Mid = Shoulder + FVector2f(FMath::Sin(Angle) * F, FMath::Cos(Angle)) * 0.160f;
			const FVector2f Hand = Mid + FVector2f(FMath::Sin(Angle + Elbow) * F, FMath::Cos(Angle + Elbow)) * 0.150f;
			Figure.Limb(Shoulder, Mid, 0.035f * W, 0.026f);
			Figure.Limb(Mid, Hand, 0.026f, 0.017f);
			Figure.Oval(Hand, 0.018f, 0.024f);
			return Hand;
		};

		FEndFigure Behind;
		if (!Person.bRifle)
		{
			const FVector2f Hand = AddArm(Behind, Swing);
			if (Person.bBag)
			{
				const FVector2f Bag[] = {Hand + FVector2f(-0.080f, 0.035f), Hand + FVector2f(-0.02f, 0.022f), Hand + FVector2f(0.02f, 0.022f), Hand + FVector2f(0.080f, 0.035f), Hand + FVector2f(0.088f, 0.145f), Hand + FVector2f(-0.088f, 0.145f)};
				Behind.Add(Bag, Hand + FVector2f(0.0f, 0.085f));
			}
		}
		AddLeg(Behind, Far);
		PaintFigure(Frame, Behind, Person, Hips, 0.42f);

		FEndFigure Figure;
		AddLeg(Figure, Near);
		if (Person.bSoldier)
		{
			const FVector2f Pack[] = {P(-0.140f, -0.318f), P(-0.060f, -0.335f), P(-0.045f, -0.080f), P(-0.135f, -0.075f), P(-0.158f, -0.110f), P(-0.162f, -0.280f)};
			Figure.Add(Pack, P(-0.105f, -0.200f));
			// Belt and pouches.
			const FVector2f Belt[] = {P(-0.082f, -0.055f), P(0.090f, -0.055f), P(0.096f, 0.015f), P(0.060f, 0.045f), P(-0.070f, 0.045f), P(-0.096f, 0.010f)};
			Figure.Add(Belt, P(0.0f, -0.005f));
		}
		if (Person.bCoat)
		{
			// Swings against the legs.
			const float Sway = 0.030f * Person.Stride * FMath::Sin(Person.Walk * 2.0f);
			const FVector2f Skirt[] = {P(-0.070f * W, -0.10f), P(0.070f * W, -0.10f), P(0.088f * W + Sway * 0.5f, 0.080f), P(0.096f * W + Sway, 0.205f), P(-0.112f * W + Sway, 0.222f), P(-0.092f * W + Sway * 0.5f, 0.080f)};
			Figure.Add(Skirt, P(0.0f, 0.06f));
		}
		const float Chest = Person.bSoldier ? 1.18f : 1.04f;
		const FVector2f Torso[] = {
			P(-0.028f, -0.350f), P(-0.058f * W * Chest, -0.326f), P(-0.080f * W * Chest, -0.285f), P(-0.084f * W * Chest, -0.215f), P(-0.066f * W * Chest, -0.095f), P(-0.072f * W, 0.030f),
			P(0.066f * W, 0.030f), P(0.064f * W * Chest, -0.095f), P(0.084f * W * Chest, -0.200f), P(0.076f * W * Chest, -0.285f), P(0.050f * W * Chest, -0.326f), P(0.026f, -0.350f)};
		Figure.Add(Torso, P(0.0f, -0.170f));
		const FVector2f Skull = P(0.020f, -0.412f);
		Figure.Limb(P(0.002f, -0.325f), P(0.012f, -0.385f), 0.030f, 0.028f);
		if (Person.bSoldier)
		{
			// Helmet with a short brow, over the jaw.
			Figure.Oval(Skull + FVector2f(0.004f * F, 0.018f), 0.044f, 0.054f);
			const FVector2f Helmet[] = {Skull + FVector2f(-0.060f * F, 0.022f), Skull + FVector2f(-0.066f * F, -0.016f), Skull + FVector2f(-0.048f * F, -0.056f), Skull + FVector2f(-0.008f * F, -0.076f), Skull + FVector2f(0.034f * F, -0.066f),
				Skull + FVector2f(0.060f * F, -0.036f), Skull + FVector2f(0.076f * F, -0.008f), Skull + FVector2f(0.020f * F, -0.004f), Skull + FVector2f(-0.012f * F, 0.030f)};
			Figure.Add(Helmet, Skull + FVector2f(-0.008f * F, -0.026f));
		}
		else
		{
			Figure.Oval(Skull, 0.047f, 0.058f);
			// Hair or a hood, and the face in front of it.
			Figure.Oval(Skull + FVector2f(-0.014f * F, -0.010f), 0.050f, 0.056f);
			Figure.Oval(Skull + FVector2f(0.042f * F, 0.010f), 0.012f, 0.012f);
		}
		if (Person.bRifle)
		{
			// Low ready: the stock at the shoulder, the muzzle towards the ground in front.
			const FVector2f Grip = P(0.095f, -0.165f);
			const FVector2f Guard = P(0.200f, -0.128f);
			const FVector2f Stock[] = {P(-0.004f, -0.245f), P(0.026f, -0.268f), P(0.160f, -0.200f), P(0.150f, -0.158f), P(0.010f, -0.205f)};
			Figure.Add(Stock, P(0.070f, -0.215f));
			const FVector2f Barrel[] = {P(0.140f, -0.205f), P(0.270f, -0.148f), P(0.272f, -0.130f), P(0.395f, -0.076f), P(0.391f, -0.066f), P(0.262f, -0.112f), P(0.135f, -0.162f)};
			Figure.Add(Barrel, P(0.230f, -0.150f));
			const FVector2f Magazine[] = {P(0.128f, -0.180f), P(0.160f, -0.166f), P(0.142f, -0.096f), P(0.112f, -0.106f)};
			Figure.Add(Magazine, P(0.136f, -0.140f));
			const FVector2f Elbow = P(0.015f, -0.120f);
			Figure.Limb(Shoulder, Elbow, 0.039f * W, 0.028f);
			Figure.Limb(Elbow, Grip, 0.028f, 0.019f);
			Figure.Limb(P(0.050f, -0.265f), P(0.110f, -0.120f), 0.032f, 0.024f);
			Figure.Limb(P(0.110f, -0.120f), Guard, 0.024f, 0.018f);
		}
		PaintFigure(Frame, Figure, Person, Hips, 1.0f);
		if (!Person.bRifle)
		{
			// In front of the body, and just visible against it.
			FEndFigure Arm;
			AddArm(Arm, -Swing);
			PaintFigure(Frame, Arm, Person, Hips, 0.55f);
		}
	}

	/** From behind, walking away. */
	void PaintBackOf(FAHStoryFrame& Frame, const FEndPerson& Person)
	{
		const float Sway = 0.010f * Person.Stride * FMath::Sin(Person.Walk);
		const FVector2f Hips = Person.Feet - FVector2f(0.0f, (0.520f + 0.008f * Person.Stride * FMath::Cos(Person.Walk * 2.0f)) * Person.Tall);
		const float W = Person.Wide;
		FEndFigure Figure;
		for (const float Side : {-1.0f, 1.0f})
		{
			// The foot that swings is off the ground and the knee comes forward, which shortens the leg.
			const float Up = 0.060f * Person.Stride * FMath::Max(0.0f, Side * FMath::Sin(Person.Walk));
			const FVector2f Hip(Side * 0.043f + Sway, -0.010f);
			const FVector2f Knee(Side * 0.054f + Sway * 0.5f, 0.245f - Up * 0.4f);
			const FVector2f Ankle(Side * 0.052f, 0.480f - Up);
			Figure.Limb(Hip, Knee, 0.060f, 0.040f);
			Figure.Limb(Knee, Knee + (Ankle - Knee) * 0.36f, 0.039f, 0.041f);
			Figure.Limb(Knee + (Ankle - Knee) * 0.36f, Ankle, 0.041f, 0.026f);
			const FVector2f Boot[] = {Ankle + FVector2f(-0.033f, -0.05f), Ankle + FVector2f(0.033f, -0.05f), Ankle + FVector2f(0.038f + Side * 0.006f, 0.040f), Ankle + FVector2f(-0.038f + Side * 0.006f, 0.040f)};
			Figure.Add(Boot, Ankle);
			// The arms swing against the legs: seen from behind they get shorter and longer.
			const float Bend = 0.030f * Person.Stride * Side * FMath::Sin(Person.Walk);
			const FVector2f Shoulder(Side * 0.108f * W + Sway, -0.285f);
			const FVector2f Elbow(Side * 0.134f * W + Sway, -0.130f + Bend * 0.4f);
			const FVector2f Hand(Side * 0.128f * W + Sway, 0.005f + Bend);
			Figure.Limb(Shoulder, Elbow, 0.039f, 0.028f);
			Figure.Limb(Elbow, Hand, 0.028f, 0.019f);
			Figure.Oval(Hand, 0.018f, 0.024f);
		}
		const FVector2f Torso[] = {
			{-0.032f + Sway, -0.355f}, {-0.095f * W + Sway, -0.330f}, {-0.128f * W + Sway, -0.290f}, {-0.112f * W + Sway, -0.200f}, {-0.086f * W + Sway, -0.080f}, {-0.092f + Sway, 0.035f},
			{0.092f + Sway, 0.035f}, {0.086f * W + Sway, -0.080f}, {0.112f * W + Sway, -0.200f}, {0.128f * W + Sway, -0.290f}, {0.095f * W + Sway, -0.330f}, {0.032f + Sway, -0.355f}};
		Figure.Add(Torso, FVector2f(Sway, -0.160f));
		const FVector2f Skull(Sway * 1.4f, -0.412f);
		Figure.Limb(FVector2f(Sway, -0.330f), Skull, 0.032f, 0.032f);
		Figure.Oval(Skull, 0.060f, 0.068f);
		PaintFigure(Frame, Figure, Person, Hips, 1.0f);
		FEndFigure Pack;
		const FVector2f Shape[] = {{-0.078f + Sway, -0.312f}, {0.078f + Sway, -0.312f}, {0.090f + Sway, -0.275f}, {0.090f + Sway, -0.080f}, {0.074f + Sway, -0.058f}, {-0.074f + Sway, -0.058f}, {-0.090f + Sway, -0.080f}, {-0.090f + Sway, -0.275f}};
		Pack.Add(Shape, FVector2f(Sway, -0.180f));
		PaintFigure(Frame, Pack, Person, Hips, 0.30f);
		// The rifle hangs across the back.
		FEndFigure Rifle;
		Rifle.Limb(FVector2f(-0.090f + Sway, -0.345f), FVector2f(0.105f + Sway, -0.020f), 0.010f, 0.014f);
		PaintFigure(Frame, Rifle, Person, Hips, 0.45f);
	}

	/** Dust or smoke: a soft heap that grows and thins out. */
	void PaintPuff(FAHStoryFrame& Frame, const FVector2f& At, float Reach, const FLinearColor& Color, int32 Seed)
	{
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2f Off((Chance(Seed * 7 + Index * 2) - 0.5f) * 1.3f, (Chance(Seed * 7 + Index * 2 + 1) - 0.7f) * 0.7f);
			Frame.Glow(At + Off * Reach, Reach * (0.55f + 0.5f * Chance(Seed * 11 + Index)), Color, 0.72f);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Level 1: the line stands, the survivors leave behind it
	// ---------------------------------------------------------------------------------------------

	void PaintLine(FAHStoryFrame& Frame, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		const float W = Frame.Size.X;
		const float H = Frame.Size.Y;
		const FLinearColor Fire = StoryTone(0xD0, 0x72, 0x30);
		PaintRuins(Frame, Local, StoryTone(0x1C, 0x20, 0x22), Fire, 0.86f);
		// The way out: the cold lamps of Transit North.
		const FVector2f Exit(W * 0.045f, H * 0.52f);
		Frame.Glow(Exit, H * 0.62f, Signal(0.30f), 0.8f);
		Frame.Glow(Exit, H * 0.24f, StoryTone(0xD8, 0xF0, 0xF6, 0.45f));
		const float Ground = H * 0.695f;
		Frame.Quad(FVector2f(0.0f, H * 0.64f), FVector2f(W, H * 0.64f), FVector2f(W, H), FVector2f(0.0f, H),
			StoryTone(0x1E, 0x2A, 0x30), StoryTone(0x33, 0x20, 0x14), StoryTone(0x06, 0x05, 0x05), StoryTone(0x05, 0x07, 0x09));

		struct FWalker { float X; float Tall; float Row; int32 Kind; };
		// Kind: 0 plain, 1 coat, 2 with a bag, 3 child.
		const FWalker Walkers[] = {
			{0.560f, 0.185f, 0.0f, 1}, {0.475f, 0.178f, 0.0f, 0}, {0.400f, 0.186f, 0.0f, 2}, {0.330f, 0.180f, 0.0f, 1}, {0.262f, 0.184f, 0.0f, 0}, {0.170f, 0.182f, 0.0f, 2},
			{0.610f, 0.262f, 1.0f, 2}, {0.500f, 0.250f, 1.0f, 1}, {0.462f, 0.160f, 1.0f, 3}, {0.350f, 0.266f, 1.0f, 0}, {0.235f, 0.252f, 1.0f, 1}};
		for (int32 Index = 0; Index < 11; ++Index)
		{
			const FWalker& Walker = Walkers[Index];
			if (Index == 6)
			{
				// Between the rows hangs smoke.
				Frame.Fade(FVector2f(0.0f, H * 0.40f), FVector2f(W, H * 0.67f), StoryTone(0x2A, 0x2C, 0x2C, 0.0f), StoryTone(0x3A, 0x34, 0x2E, 0.42f));
			}
			FEndPerson Person;
			Person.Tall = Walker.Tall * H;
			Person.Stride = Walker.Kind == 3 ? 0.95f : 0.72f + 0.12f * Chance(Index + 71);
			const float Pace = PaceOf(Person.Stride) * Person.Tall;
			// A little under one pace a second; people who are tired and carry something.
			const float Way = Local * 0.80f * (0.262f * H) * PaceOf(0.78f) * (Walker.Row > 0.5f ? 1.0f : 0.70f);
			Person.Walk = Way / Pace * StoryTau + Chance(Index + 31) * StoryTau;
			Person.Feet = FVector2f(Walker.X * W - Way, Walker.Row > 0.5f ? Ground + H * 0.022f : Ground - H * 0.028f);
			Person.Facing = -1.0f;
			Person.Lean = 0.05f + 0.08f * Chance(Index + 11);
			Person.Wide = 0.90f + 0.25f * Chance(Index + 51);
			Person.bCoat = Walker.Kind == 1;
			Person.bBag = Walker.Kind == 2;
			// Lit by the way out, and by the fire they leave.
			const float Near = 1.0f - FMath::Clamp(Person.Feet.X / (W * 0.62f), 0.0f, 1.0f);
			Person.Light = FVector2f(FMath::Lerp(0.8f, -0.9f, Rise(0.25f, 0.65f, Near)), -0.5f);
			Person.Rim = Blend(StoryTone(0xE8, 0x9A, 0x54), StoryTone(0xB8, 0xDC, 0xE6), Rise(0.25f, 0.65f, Near));
			if (Walker.Row < 0.5f)
			{
				Person.Top = StoryTone(0x2C, 0x31, 0x33);
				Person.Bottom = StoryTone(0x16, 0x18, 0x19);
				Person.Rim.A = 0.55f;
			}
			PaintPerson(Frame, Person);
		}

		// The barricade and the two who hold it.
		const auto Barrier = [&](float X, float Tall, float Wide, float Tip)
		{
			FStoryBody Block;
			Block.Origin = FVector2f(X * W, Ground + 0.045f * H);
			Block.Scale = H;
			Block.Light = FVector2f(0.6f, -0.8f);
			Block.RimColor = StoryTone(0xF2, 0xA0, 0x54, 0.85f);
			Block.Top = StoryTone(0x2A, 0x2B, 0x2A);
			Block.Bottom = StoryTone(0x0B, 0x0C, 0x0D);
			Block.RimWidth = 0.008f;
			const FVector2f Shape[] = {{-Wide * 0.5f, 0.0f}, {-Wide * 0.42f, -Tall * 0.45f}, {-Wide * 0.40f + Tip, -Tall}, {Wide * 0.38f + Tip, -Tall * 0.94f}, {Wide * 0.42f, -Tall * 0.45f}, {Wide * 0.5f, 0.0f}};
			PaintBody(Frame, Block, Shape, FVector2f(0.0f, -Tall * 0.4f), false);
		};
		Barrier(0.965f, 0.120f, 0.170f, 0.0f);
		FEndPerson Lucian;
		Lucian.bSoldier = true;
		Lucian.bRifle = true;
		Lucian.Tall = 0.318f * H;
		Lucian.Feet = FVector2f(0.835f * W, Ground + 0.040f * H + FMath::Sin(Local * 1.5f) * 0.6f * Unit);
		Lucian.Rim = StoryTone(0xF6, 0xAC, 0x62);
		Lucian.Lean = 0.03f + 0.006f * FMath::Sin(Local * 1.5f);
		Lucian.Wide = 1.08f;
		PaintPerson(Frame, Lucian);
		// Maya looks after the ones who leave.
		FEndPerson Maya = Lucian;
		Maya.Tall = 0.296f * H;
		Maya.Facing = -1.0f;
		Maya.Wide = 0.96f;
		Maya.Feet = FVector2f(0.722f * W, Ground + 0.034f * H + FMath::Sin(Local * 1.5f + 1.4f) * 0.6f * Unit);
		PaintPerson(Frame, Maya);
		Barrier(0.905f, 0.105f, 0.190f, 0.006f);
		PaintAsh(Frame, Local + 5.0f, 80, StoryTone(0xF0, 0xA0, 0x58, 0.70f));
	}

	// ---------------------------------------------------------------------------------------------
	// Level 2: what the survivor has seen
	// ---------------------------------------------------------------------------------------------

	void PaintSurvivor(FAHStoryFrame& Frame, float Local)
	{
		const float H = Frame.Size.Y;
		const float Unit = H / 1080.0f;
		const FVector2f Centre(Frame.Size.X * 0.52f, H * 0.405f);
		const float Half = H * 0.52f;
		const float Turn = Rise(2.3f, 5.0f, Local);
		// Opens, blinks once, then stares.
		float Open = Rise(0.35f, 1.15f, Local);
		Open *= 1.0f - 0.96f * Rise(1.75f, 1.87f, Local) * (1.0f - Rise(1.92f, 2.15f, Local));
		Open = Open * (1.0f + 0.13f * Turn);

		const auto Upper = [&](float X) { const float K = FMath::Max(0.0f, 1.0f - X * X); return -Half * (0.400f * FMath::Pow(K, 0.72f) * (1.0f - 0.16f * X) * Open - 0.02f - 0.05f * X); };
		const auto Lower = [&](float X) { const float K = FMath::Max(0.0f, 1.0f - X * X); return Half * (0.200f * FMath::Pow(K, 0.95f) * (0.35f + 0.65f * Open) + 0.02f + 0.05f * X); };

		// The white of the eye, in the shadow of the lid.
		constexpr int32 Columns = 72;
		const FLinearColor White = Blend(StoryTone(0x8C, 0x82, 0x78), StoryTone(0x7E, 0x94, 0x9C), Turn);
		for (int32 Index = 0; Index < Columns; ++Index)
		{
			const float X0 = -1.0f + 2.0f * static_cast<float>(Index) / static_cast<float>(Columns);
			const float X1 = -1.0f + 2.0f * static_cast<float>(Index + 1) / static_cast<float>(Columns);
			const auto Shade = [&](float X, float Bright) { return Blend(StoryTone(0x12, 0x10, 0x10), White, Bright * (1.0f - 0.80f * X * X)); };
			const auto At = [&](float X, float Y) { return Centre + FVector2f(X * Half, Y); };
			const float M0 = FMath::Lerp(Upper(X0), Lower(X0), 0.42f);
			const float M1 = FMath::Lerp(Upper(X1), Lower(X1), 0.42f);
			Frame.Quad(At(X0, Upper(X0)), At(X1, Upper(X1)), At(X1, M1), At(X0, M0), Shade(X0, 0.12f), Shade(X1, 0.12f), Shade(X1, 0.80f), Shade(X0, 0.80f));
			Frame.Quad(At(X0, M0), At(X1, M1), At(X1, Lower(X1)), At(X0, Lower(X0)), Shade(X0, 0.80f), Shade(X1, 0.80f), Shade(X1, 0.42f), Shade(X0, 0.42f));
		}

		// The iris: fibres around the pupil, brown at first.
		const FVector2f Gaze = Centre + FVector2f((-0.030f + 0.030f * Turn + 0.004f * FMath::Sin(Local * 7.0f)) * Half, (-0.030f + 0.003f * FMath::Sin(Local * 5.0f + 1.0f)) * Half);
		const float Iris = Half * 0.300f;
		const float Pupil = Iris * FMath::Lerp(0.40f, 0.24f, Turn);
		constexpr int32 Fibres = 120;
		for (int32 Index = 0; Index < Fibres; ++Index)
		{
			const float A0 = StoryTau * static_cast<float>(Index) / static_cast<float>(Fibres);
			const float A1 = StoryTau * static_cast<float>(Index + 1) / static_cast<float>(Fibres);
			const FVector2f D0(FMath::Cos(A0), FMath::Sin(A0));
			const FVector2f D1(FMath::Cos(A1), FMath::Sin(A1));
			const float Fibre = 0.55f + 0.45f * Chance(Index * 3 + 900);
			// Darker under the lid.
			const float Lit = Fibre * (0.72f + 0.38f * D0.Y);
			// The change runs outwards from the pupil, uneven from fibre to fibre.
			const float Mine = Rise(0.0f, 0.55f, Turn * 1.5f - 0.5f * Chance(Index / 3 + 1200));
			const FLinearColor Inside = Blend(StoryTone(0xA8, 0x68, 0x34), StoryTone(0xC8, 0xF2, 0xFA), Mine);
			const FLinearColor Outside = Blend(StoryTone(0x4E, 0x2C, 0x18), StoryTone(0x3C, 0x86, 0x9C), Mine);
			const FLinearColor Rim = StoryTone(0x0C, 0x0A, 0x0A);
			const FLinearColor In = Blend(StoryBlack, Inside, Lit);
			const FLinearColor Out = Blend(StoryBlack, Outside, Lit);
			Frame.Quad(Gaze + D0 * Pupil, Gaze + D1 * Pupil, Gaze + D1 * Iris * 0.62f, Gaze + D0 * Iris * 0.62f, In, In, Out, Out);
			Frame.Quad(Gaze + D0 * Iris * 0.62f, Gaze + D1 * Iris * 0.62f, Gaze + D1 * Iris * 0.92f, Gaze + D0 * Iris * 0.92f, Out, Out, Blend(Out, Rim, 0.45f), Blend(Out, Rim, 0.45f));
			Frame.Quad(Gaze + D0 * Iris * 0.92f, Gaze + D1 * Iris * 0.92f, Gaze + D1 * Iris * 1.04f, Gaze + D0 * Iris * 1.04f, Blend(Out, Rim, 0.45f), Blend(Out, Rim, 0.45f), Faded(Rim, 0.0f), Faded(Rim, 0.0f));
			Frame.Quad(Gaze, Gaze, Gaze + D1 * Pupil, Gaze + D0 * Pupil, StoryBlack);
			Frame.Quad(Gaze + D0 * Pupil, Gaze + D1 * Pupil, Gaze + D1 * Pupil * 1.14f, Gaze + D0 * Pupil * 1.14f, StoryBlack, StoryBlack, StoryNone, StoryNone);
		}

		// Threads of the Veil: out of the pupil, across the iris and into the white.
		for (int32 Thread = 0; Thread < 26; ++Thread)
		{
			const float Grow = Rise(0.0f, 1.0f, Turn * 1.6f - 0.6f * Chance(Thread * 5 + 1500));
			if (Grow <= 0.01f) continue;
			float Angle = StoryTau * (static_cast<float>(Thread) + 0.6f * Chance(Thread * 5 + 1501)) / 26.0f;
			const float Reach = (1.15f + 1.35f * Chance(Thread * 5 + 1502)) * Iris * Grow;
			FVector2f Last = Gaze + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Pupil * 0.96f;
			constexpr int32 Joints = 9;
			for (int32 Joint = 1; Joint <= Joints; ++Joint)
			{
				const float Along = static_cast<float>(Joint) / static_cast<float>(Joints);
				Angle += (Chance(Thread * 41 + Joint + 1600) - 0.5f) * 0.34f;
				const FVector2f Next = Gaze + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle) * 0.86f) * FMath::Lerp(Pupil, FMath::Max(Pupil, Reach), Along);
				const float Beat = 0.65f + 0.35f * FMath::Sin(Local * 6.0f - Along * 5.0f + static_cast<float>(Thread));
				Frame.Line(Last, Next, (2.8f - 1.9f * Along) * Unit, StoryTone(0xB4, 0xEE, 0xFA, Beat * (1.0f - Along * 0.6f)), StoryTone(0xB4, 0xEE, 0xFA, Beat * (1.0f - Along * 0.6f)));
				Last = Next;
			}
			Frame.Glow(Last, 9.0f * Unit, StoryTone(0xC8, 0xF4, 0xFC, 0.55f * Grow));
		}
		Frame.Glow(Gaze, Iris * 1.7f, StoryTone(0x86, 0xD4, 0xE8, 0.34f * Turn));
		Frame.Glow(Gaze, Pupil * 1.25f, FLinearColor(0.0f, 0.0f, 0.0f, 0.85f * Turn));

		// The lamp of the platform and the fire above it, mirrored.
		const FVector2f Lamp = Gaze + FVector2f(-0.36f, -0.40f) * Iris;
		Frame.Quad(Lamp, Lamp + FVector2f(0.30f, -0.05f) * Iris, Lamp + FVector2f(0.32f, 0.17f) * Iris, Lamp + FVector2f(0.02f, 0.20f) * Iris, StoryTone(0xF4, 0xF6, 0xF2, 0.86f));
		Frame.Glow(Gaze + FVector2f(0.42f, 0.44f) * Iris, 0.15f * Iris, StoryTone(0xF0, 0xB0, 0x70, 0.45f));

		// Skin: over everything, so that the lids close on it.
		const auto Skin = [&](const FVector2f& At, float Shadow)
		{
			const FVector2f Off = (At - Centre) / Half;
			const float Warm = FMath::Clamp(0.42f + 0.34f * Off.X - 0.30f * Off.Y, 0.0f, 1.0f);
			FLinearColor Color = Blend(StoryTone(0x1A, 0x12, 0x10), StoryTone(0x7A, 0x4C, 0x36), Warm * (1.0f - Shadow));
			return Blend(Color, StoryTone(0x2A, 0x4C, 0x58), 0.40f * Turn * FMath::Max(0.0f, 1.0f - Off.Size() * 0.62f));
		};
		const float Edge = Frame.Size.X / Half * 0.60f;
		constexpr int32 Strips = 96;
		for (int32 Index = 0; Index < Strips; ++Index)
		{
			const float X0 = -Edge + 2.0f * Edge * static_cast<float>(Index) / static_cast<float>(Strips);
			const float X1 = -Edge + 2.0f * Edge * static_cast<float>(Index + 1) / static_cast<float>(Strips);
			const auto UpperAt = [&](float X, float Row)
			{
				const float Rim = Upper(FMath::Clamp(X, -1.0f, 1.0f));
				// Rim of the lid, its fold, the hollow under the brow, the brow, the top of the picture.
				const float Fold = FMath::Min(Rim - 0.030f * Half, -Half * (0.34f * FMath::Max(0.0f, 1.0f - 0.72f * X * X) + 0.10f));
				const float Rows[] = {Rim, Rim - 0.022f * Half, Fold, Fold - 0.045f * Half, -0.86f * Half, -1.3f * Half};
				return Centre + FVector2f(X * Half, Rows[static_cast<int32>(Row)]);
			};
			// Beyond the corners of the eye there is no lid that could throw a shadow.
			const float Lid = 1.0f - Rise(0.94f, 1.22f, FMath::Abs(X0 + X1) * 0.5f);
			const float Shadows[] = {FMath::Lerp(0.40f, 0.82f, Lid), FMath::Lerp(0.40f, 0.30f, Lid), FMath::Lerp(0.38f, 0.12f, Lid), FMath::Lerp(0.38f, 0.70f, Lid), 0.34f, 0.62f};
			for (int32 Row = 0; Row < 5; ++Row)
			{
				const FVector2f A = UpperAt(X0, static_cast<float>(Row));
				const FVector2f B = UpperAt(X1, static_cast<float>(Row));
				const FVector2f C = UpperAt(X1, static_cast<float>(Row + 1));
				const FVector2f D = UpperAt(X0, static_cast<float>(Row + 1));
				Frame.Quad(A, B, C, D, Skin(A, Shadows[Row]), Skin(B, Shadows[Row]), Skin(C, Shadows[Row + 1]), Skin(D, Shadows[Row + 1]));
			}
			const auto LowerAt = [&](float X, int32 Row)
			{
				const float Rim = Lower(FMath::Clamp(X, -1.0f, 1.0f));
				const float Rows[] = {Rim, Rim + 0.028f * Half, Rim + 0.12f * Half, Rim + 0.26f * Half, 1.4f * Half};
				return Centre + FVector2f(X * Half, Rows[Row]);
			};
			const float Under[] = {FMath::Lerp(0.40f, 0.05f, Lid), FMath::Lerp(0.40f, 0.18f, Lid), FMath::Lerp(0.42f, 0.55f, Lid), FMath::Lerp(0.40f, 0.25f, Lid), 0.75f};
			for (int32 Row = 0; Row < 4; ++Row)
			{
				const FVector2f A = LowerAt(X0, Row);
				const FVector2f B = LowerAt(X1, Row);
				const FVector2f C = LowerAt(X1, Row + 1);
				const FVector2f D = LowerAt(X0, Row + 1);
				Frame.Quad(A, B, C, D, Skin(A, Under[Row]), Skin(B, Under[Row]), Skin(C, Under[Row + 1]), Skin(D, Under[Row + 1]));
			}
		}
		// Lashes and brow.
		for (int32 Index = 0; Index < 46; ++Index)
		{
			const float X = FMath::Lerp(-0.90f, 0.96f, (static_cast<float>(Index) + 0.6f * Chance(Index + 1700)) / 46.0f);
			const FVector2f Root = Centre + FVector2f(X * Half, Upper(X) + 1.0f * Unit);
			const float Long = (0.060f + 0.045f * Chance(Index + 1750)) * Half;
			const float Lift = FMath::Lerp(0.35f, -0.75f, Open);
			const FVector2f Tip = Root + FVector2f(X * 0.85f, Lift).GetSafeNormal() * Long;
			Frame.Line(Root, Tip, 3.0f * Unit, StoryTone(0x06, 0x05, 0x05), StoryTone(0x06, 0x05, 0x05, 0.25f));
		}
		for (int32 Index = 0; Index < 170; ++Index)
		{
			const float X = FMath::Lerp(-0.98f, 1.12f, Chance(Index * 2 + 1800));
			const float Thick = 0.075f * (1.0f - 0.55f * FMath::Abs(X + 0.15f));
			const float Y = -0.66f - 0.10f * (1.0f - (X - 0.15f) * (X - 0.15f)) + (Chance(Index * 2 + 1801) - 0.5f) * 2.0f * Thick;
			const FVector2f Root = Centre + FVector2f(X, Y) * Half;
			Frame.Line(Root, Root + FVector2f(0.090f, -0.018f + 0.05f * X) * Half, 2.4f * Unit, StoryTone(0x0A, 0x07, 0x06, 0.80f), StoryTone(0x0A, 0x07, 0x06, 0.0f));
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Level 3: on the way to the Cathedral
	// ---------------------------------------------------------------------------------------------

	/** The Cathedral from far away: slabs without a window, older than anything around it. */
	void PaintCathedral(FAHStoryFrame& Frame, const FVector2f& Foot, float Tall, const FLinearColor& Stone, const FLinearColor& Haze, float Fall)
	{
		struct FSlab { float X; float Wide; float Top; float Lean; };
		const FSlab Slabs[] = {{-0.46f, 0.15f, 0.42f, 0.015f}, {0.44f, 0.16f, 0.47f, -0.020f}, {-0.27f, 0.17f, 0.70f, 0.020f}, {0.26f, 0.15f, 0.78f, -0.014f}, {0.0f, 0.24f, 1.00f, 0.0f}};
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const FSlab& Slab = Slabs[Index];
			// One after the other they sink and lean over.
			const float Mine = FMath::Clamp(Fall * 1.7f - 0.17f * static_cast<float>(Index), 0.0f, 1.0f);
			const float Down = Mine * Mine;
			const float Tip = Slab.Lean + (Index % 2 == 0 ? -1.0f : 1.0f) * 0.34f * Down;
			const float Top = Slab.Top * (1.0f - 0.72f * Down);
			const auto P = [&](float X, float Y) { return Foot + FVector2f(Slab.X + X * Slab.Wide + Tip * Y, -Y) * Tall; };
			const FLinearColor Low = Blend(Stone, Haze, 0.85f);
			const FLinearColor Dark = Blend(Stone, StoryBlack, 0.45f);
			Frame.Quad(P(-0.36f, Top), P(0.10f, Top * 1.02f), P(0.12f, 0.0f), P(-0.5f, 0.0f), Stone, Stone, Low, Low);
			Frame.Quad(P(0.10f, Top * 1.02f), P(0.36f, Top * 0.95f), P(0.5f, 0.0f), P(0.12f, 0.0f), Dark, Dark, Blend(Low, Dark, 0.3f), Low);
			const FLinearColor Seam = Signal(0.75f * (1.0f - Mine));
			Frame.Line(P(-0.10f, Top * 0.92f), P(-0.13f, Top * 0.40f), FMath::Max(1.0f, Tall * 0.0035f), Seam, Faded(Seam, 0.0f));
		}
	}

	void PaintDrive(FAHStoryFrame& Frame, float Local)
	{
		const float W = Frame.Size.X;
		const float H = Frame.Size.Y;
		const float Unit = H / 1080.0f;
		const float Speed = 520.0f * Unit;
		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x0B, 0x10, 0x14), StoryTone(0x3A, 0x34, 0x2C));
		// Its light stands behind the Cathedral.
		const FVector2f Far(W * 0.225f + Local * 5.0f * Unit, H * 0.625f);
		Frame.Glow(Far - FVector2f(0.0f, H * 0.26f), H * 0.62f, StoryTone(0x6E, 0x9E, 0xAE, 0.34f));
		Frame.Glow(FVector2f(W * 0.94f, H * 0.62f), H * 0.75f, StoryTone(0xC4, 0x6C, 0x30, 0.42f), 0.7f);
		PaintCathedral(Frame, Far, H * (0.50f + 0.010f * Local), StoryTone(0x0E, 0x14, 0x18), StoryTone(0x38, 0x3C, 0x3C), 0.0f);
		PaintSkyline(Frame, H * 0.645f, H * 0.19f, -900.0f * Unit + Local * 26.0f * Unit, 7717, StoryTone(0x1E, 0x22, 0x23), StoryTone(0x3A, 0x34, 0x2C), 0.0f);
		PaintSkyline(Frame, H * 0.665f, H * 0.24f, -1900.0f * Unit + Local * 110.0f * Unit, 9311, StoryTone(0x11, 0x15, 0x17), StoryTone(0x26, 0x23, 0x1F), 0.02f);

		const float Ground = H * 0.695f;
		Frame.Fade(FVector2f(0.0f, H * 0.655f), Frame.Size, StoryTone(0x2C, 0x28, 0x23), StoryTone(0x06, 0x06, 0x06));
		// Stones and ruts that rush past.
		for (int32 Index = 0; Index < 90; ++Index)
		{
			const float Near = Chance(Index * 3 + 2100);
			const float Y = FMath::Lerp(H * 0.668f, H * 0.93f, Near * Near);
			const float Rush = Speed * (0.55f + 1.7f * Near * Near);
			const float Span = W + 500.0f * Unit;
			const float X = FMath::Frac(Chance(Index * 3 + 2101) + Local * Rush / Span) * Span - 250.0f * Unit;
			const float Long = (16.0f + 130.0f * Near) * Unit;
			Frame.Line(FVector2f(X, Y), FVector2f(X + Long, Y), (1.2f + 3.2f * Near) * Unit, StoryTone(0x6A, 0x5A, 0x46, 0.40f), StoryTone(0x6A, 0x5A, 0x46, 0.0f));
		}
		// Fire from behind that no longer reaches it.
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float Beat = FMath::Frac(Local * 0.62f + 0.21f * static_cast<float>(Index));
			const FVector2f From(W * 1.02f, H * (0.44f + 0.045f * static_cast<float>(Index)));
			const FVector2f To(W * (0.10f + 0.10f * static_cast<float>(Index)), H * (0.30f + 0.05f * static_cast<float>(Index)));
			if (Beat > 0.30f) continue;
			const float A = Beat / 0.30f;
			Frame.Line(FMath::Lerp(From, To, A), FMath::Lerp(From, To, FMath::Min(1.0f, A + 0.09f)), 3.0f * Unit, StoryTone(0x9A, 0xE4, 0xF2, 0.0f), StoryTone(0xC8, 0xF4, 0xFC, 0.85f));
		}

		const float Size = H * 0.245f;
		const float Bump = FMath::Sin(Local * 11.0f) * 2.4f + FMath::Sin(Local * 17.3f) * 1.6f;
		const FVector2f Car(W * (0.70f - 0.115f * Rise(0.0f, 5.5f, Local)), Ground - 0.40f * Size + Bump * Unit);
		// The dust it leaves behind.
		for (int32 Index = 0; Index < 30; ++Index)
		{
			const float Age = FMath::Frac(Local * 0.75f + static_cast<float>(Index) / 30.0f);
			const FVector2f At = Car + FVector2f(0.95f * Size + Age * Speed * 1.05f, 0.34f * Size - Age * 0.55f * Size * Chance(Index + 2300));
			PaintPuff(Frame, At, Size * (0.16f + 0.62f * Age), StoryTone(0x74, 0x62, 0x4C, 0.17f * (1.0f - Age) * Rise(0.0f, 0.10f, Age)), Index + 2350);
		}
		PaintManticore(Frame, Car, Size, Local);
		for (int32 Wheel = 0; Wheel < 4; ++Wheel)
		{
			const FVector2f Hub = Car + FVector2f(-0.72f + 0.47f * static_cast<float>(Wheel), 0.24f) * Size;
			for (int32 Bolt = 0; Bolt < 5; ++Bolt)
			{
				const float Angle = -Local * 15.0f + StoryTau * static_cast<float>(Bolt) / 5.0f;
				const FVector2f Out(FMath::Cos(Angle), FMath::Sin(Angle));
				Frame.Line(Hub + Out * 0.045f * Size, Hub + Out * 0.135f * Size, 0.020f * Size, StoryTone(0x4C, 0x50, 0x50, 0.75f), StoryTone(0x4C, 0x50, 0x50, 0.10f));
			}
			// Earth thrown up by each wheel.
			for (int32 Clod = 0; Clod < 5; ++Clod)
			{
				const float Age = FMath::Frac(Local * 2.3f + Chance(Wheel * 13 + Clod + 2500));
				const FVector2f At = Hub + FVector2f(0.14f + 0.55f * Age, 0.17f - 0.42f * Age * (1.0f - Age) * (0.6f + Chance(Clod + Wheel * 5 + 2560))) * Size;
				const float Reach = 3.2f * Unit * (1.0f - 0.5f * Age);
				Frame.Box(At - FVector2f(Reach, Reach), At + FVector2f(Reach, Reach), StoryTone(0x8A, 0x70, 0x52, 0.7f * (1.0f - Age)));
			}
		}
		PaintAsh(Frame, Local * 3.0f + 9.0f, 50, StoryTone(0xE8, 0xC0, 0x90, 0.45f));
	}

	// ---------------------------------------------------------------------------------------------
	// Level 4: the doors
	// ---------------------------------------------------------------------------------------------

	void PaintDoors(FAHStoryFrame& Frame, float Local)
	{
		const float W = Frame.Size.X;
		const float H = Frame.Size.Y;
		const float Unit = H / 1080.0f;
		const float Middle = W * 0.5f;
		const float Floor = H * 0.690f;
		const float Lintel = H * 0.085f;
		const float Part = Rise(0.7f, 4.6f, Local);
		const float Gap = H * 0.004f + H * 0.150f * Part;
		const float Bright = Rise(0.4f, 3.2f, Local);
		const FLinearColor Cold = StoryTone(0xBC, 0xE4, 0xEE);

		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x0A, 0x0E, 0x11), StoryTone(0x12, 0x17, 0x1A));
		// The wall: ribs of dark stone that lean towards the doors.
		for (int32 Rib = 9; Rib >= 1; --Rib)
		{
			for (const float Side : {-1.0f, 1.0f})
			{
				const float Near = static_cast<float>(Rib);
				const float X0 = Middle + Side * H * (0.215f + 0.085f * (Near - 1.0f) + 0.0065f * Near * Near);
				const float X1 = Middle + Side * H * (0.215f + 0.085f * Near + 0.0065f * (Near + 1.0f) * (Near + 1.0f));
				const float Tilt = Side * H * 0.045f;
				const float Glow = Bright * 0.62f / (0.6f + Near * 0.75f);
				const FLinearColor Face = Blend(StoryTone(0x10, 0x15, 0x18), StoryTone(0x5C, 0x7C, 0x88), Glow);
				const FLinearColor Deep = StoryTone(0x07, 0x0A, 0x0C);
				Frame.Quad(FVector2f(X0 - Tilt, 0.0f), FVector2f(X1 - Tilt, 0.0f), FVector2f(X1, H * 0.73f), FVector2f(X0, H * 0.73f),
					Blend(Face, Deep, 0.55f), Deep, Blend(Deep, Face, 0.25f), Face);
				Frame.Line(FVector2f(X0 - Tilt, 0.0f), FVector2f(X0, H * 0.73f), 2.2f * Unit, Faded(Cold, 0.10f + 0.10f * Bright), Faded(Cold, 0.12f + 0.55f * Glow));
			}
		}
		// What lies behind them.
		Frame.Fade(FVector2f(Middle - Gap, Lintel), FVector2f(Middle + Gap, Floor), Blend(StoryTone(0x3A, 0x5C, 0x68), Cold, Bright), Blend(StoryTone(0x6C, 0x94, 0xA0), StoryTone(0xF2, 0xFA, 0xFA), Bright));
		for (int32 Index = 0; Index < 7; ++Index)
		{
			// Columns that go on and on inside.
			const float Deep = 1.0f / (1.0f + 0.55f * static_cast<float>(Index));
			const float X = H * 0.165f * Deep;
			if (X < Gap)
			{
				for (const float Side : {-1.0f, 1.0f})
				{
					Frame.Quad(FVector2f(Middle + Side * X, Lintel), FVector2f(Middle + Side * FMath::Min(Gap, X + H * 0.018f * Deep), Lintel), FVector2f(Middle + Side * FMath::Min(Gap, X + H * 0.018f * Deep), Floor - H * 0.10f * (1.0f - Deep)), FVector2f(Middle + Side * X, Floor - H * 0.10f * (1.0f - Deep)),
						StoryTone(0x4E, 0x74, 0x82, 0.55f * Deep));
				}
			}
		}
		// The two slabs that part.
		for (const float Side : {-1.0f, 1.0f})
		{
			const float Inner = Middle + Side * Gap;
			const float Outer = Middle + Side * H * 0.222f;
			const FLinearColor Stone = StoryTone(0x16, 0x1C, 0x20);
			Frame.Quad(FVector2f(Inner, Lintel), FVector2f(Outer, Lintel), FVector2f(Outer, Floor), FVector2f(Inner, Floor), Stone, StoryTone(0x0B, 0x0F, 0x12), StoryTone(0x10, 0x15, 0x18), Blend(Stone, Cold, 0.12f * Bright));
			for (int32 Row = 0; Row < 5; ++Row)
			{
				const float Y = FMath::Lerp(Lintel, Floor, (static_cast<float>(Row) + 0.5f) / 5.0f);
				Frame.Line(FVector2f(Inner, Y), FVector2f(Outer, Y), 1.6f * Unit, Faded(Cold, 0.30f * Bright), Faded(Cold, 0.03f));
			}
			// The edge that catches the light.
			Frame.Quad(FVector2f(Inner, Lintel), FVector2f(Inner + Side * 9.0f * Unit, Lintel), FVector2f(Inner + Side * 9.0f * Unit, Floor), FVector2f(Inner, Floor), Faded(Cold, 0.95f * Bright), StoryNone, StoryNone, Faded(Cold, 0.95f * Bright));
		}
		Frame.Box(FVector2f(Middle - H * 0.235f, Lintel - H * 0.030f), FVector2f(Middle + H * 0.235f, Lintel), StoryTone(0x0D, 0x12, 0x15));
		Frame.Glow(FVector2f(Middle, H * 0.43f), H * 0.80f, Faded(Cold, 0.24f * Bright));

		// Floor, and the light that falls on it towards us.
		Frame.Fade(FVector2f(0.0f, Floor), Frame.Size, StoryTone(0x14, 0x1A, 0x1D), StoryTone(0x04, 0x05, 0x06));
		const float Spill = Gap * 3.1f + H * 0.05f;
		Frame.Quad(FVector2f(Middle - Gap, Floor), FVector2f(Middle + Gap, Floor), FVector2f(Middle + Spill, H), FVector2f(Middle - Spill, H), Faded(Cold, 0.85f * Bright), Faded(Cold, 0.85f * Bright), Faded(Cold, 0.0f), Faded(Cold, 0.0f));

		// Lucian and Maya, on their way in.
		const float Way = Rise(-0.6f, 7.4f, Local);
		for (int32 Who = 0; Who < 2; ++Who)
		{
			FEndPerson Person;
			Person.bSoldier = true;
			Person.Tall = H * FMath::Lerp(0.330f, 0.215f, Way) * (Who == 0 ? 1.0f : 0.93f);
			Person.Wide = Who == 0 ? 1.06f : 0.92f;
			Person.Feet = FVector2f(Middle + (Who == 0 ? -1.0f : 1.0f) * H * FMath::Lerp(0.110f, 0.062f, Way), Floor + H * FMath::Lerp(0.105f, 0.020f, Way) - (Who == 0 ? 0.0f : 0.010f * H));
			Person.Stride = 0.9f;
			Person.Walk = Local * 5.2f + (Who == 0 ? 0.0f : 1.9f);
			Person.Light = FVector2f(Who == 0 ? 0.7f : -0.7f, -0.75f);
			Person.Rim = Faded(StoryTone(0xD8, 0xF2, 0xF8), 0.35f + 0.65f * Bright);
			Person.Top = StoryTone(0x12, 0x17, 0x1A);
			Person.Bottom = StoryTone(0x05, 0x07, 0x08);
			// The long shadow behind the feet.
			const float Slip = (Person.Feet.X - Middle) * 0.9f;
			Frame.Quad(Person.Feet - FVector2f(0.09f * Person.Tall, 0.0f), Person.Feet + FVector2f(0.09f * Person.Tall, 0.0f), Person.Feet + FVector2f(0.16f * Person.Tall + Slip, H * 0.30f), Person.Feet + FVector2f(-0.16f * Person.Tall + Slip, H * 0.30f),
				FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Bright), FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Bright), StoryNone, StoryNone);
			PaintBackOf(Frame, Person);
		}
		// Dust in the beam.
		for (int32 Index = 0; Index < 70; ++Index)
		{
			const float Y = FMath::Frac(Chance(Index * 3 + 2701) + Local * 0.018f * (0.4f + Chance(Index + 2790))) * H * 0.72f;
			const float X = Middle + (Chance(Index * 3 + 2700) - 0.5f) * 2.0f * (Gap * 1.5f + H * 0.05f);
			const float Reach = (0.9f + 1.4f * Chance(Index * 3 + 2702)) * Unit;
			Frame.Box(FVector2f(X - Reach, Y - Reach), FVector2f(X + Reach, Y + Reach), StoryTone(0xF0, 0xFA, 0xFC, 0.50f * Bright * (0.4f + 0.6f * FMath::Sin(Local * 1.3f + static_cast<float>(Index)) * FMath::Sin(Local * 1.3f + static_cast<float>(Index)))));
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Level 5: the failsafe
	// ---------------------------------------------------------------------------------------------

	void PaintFailsafe(FAHStoryFrame& Frame, float Local, float CountdownSeconds)
	{
		const float W = Frame.Size.X;
		const float H = Frame.Size.Y;
		const float Unit = H / 1080.0f;
		constexpr float ArmedAt = 3.4f;
		const float Armed = Rise(ArmedAt, ArmedAt + 0.35f, Local);
		const float Since = Local - ArmedAt;
		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x04, 0x07, 0x09), StoryTone(0x0A, 0x10, 0x13));
		// The screen of the terminal.
		for (int32 Row = 0; Row < 60; ++Row)
		{
			const float Y = H * static_cast<float>(Row) / 60.0f;
			Frame.Box(FVector2f(0.0f, Y), FVector2f(W, Y + 1.0f * Unit), Signal(0.028f));
		}
		const FVector2f Centre(W * 0.70f, H * 0.405f);
		const float Radius = H * 0.275f;
		const float Spin = Local * 0.16f;
		const FLinearColor Wire = Blend(Signal(), Alarm(), Armed);
		const auto Project = [&](float Latitude, float Longitude, FVector2f& Out)
		{
			const FVector3f N(FMath::Cos(Latitude) * FMath::Sin(Longitude + Spin), FMath::Sin(Latitude), FMath::Cos(Latitude) * FMath::Cos(Longitude + Spin));
			// Seen a little from above.
			const float Y = N.Y * 0.940f - N.Z * 0.342f;
			const float Z = N.Y * 0.342f + N.Z * 0.940f;
			Out = Centre + FVector2f(N.X, -Y) * Radius;
			return Z;
		};
		Frame.Glow(Centre, Radius * 1.55f, Faded(Wire, 0.13f + 0.12f * Armed));
		const auto Arc = [&](float LatA, float LonA, float LatB, float LonB, float Strong)
		{
			FVector2f A;
			FVector2f B;
			const float ZA = Project(LatA, LonA, A);
			const float ZB = Project(LatB, LonB, B);
			const auto Seen = [Strong](float Z) { return Strong * (Z > 0.0f ? 0.22f + 0.50f * Z : 0.07f); };
			Frame.Line(A, B, 1.5f * Unit, Faded(Wire, Seen(ZA)), Faded(Wire, Seen(ZB)));
		};
		for (int32 Line = 0; Line < 12; ++Line)
		{
			for (int32 Step = 0; Step < 26; ++Step)
			{
				const float A = (static_cast<float>(Step) / 26.0f - 0.5f) * 0.5f * StoryTau;
				const float B = (static_cast<float>(Step + 1) / 26.0f - 0.5f) * 0.5f * StoryTau;
				Arc(A, StoryTau * static_cast<float>(Line) / 12.0f, B, StoryTau * static_cast<float>(Line) / 12.0f, 1.0f);
			}
		}
		for (int32 Line = 1; Line < 8; ++Line)
		{
			const float Latitude = (static_cast<float>(Line) / 8.0f - 0.5f) * 0.5f * StoryTau;
			for (int32 Step = 0; Step < 48; ++Step)
			{
				Arc(Latitude, StoryTau * static_cast<float>(Step) / 48.0f, Latitude, StoryTau * static_cast<float>(Step + 1) / 48.0f, 1.0f);
			}
		}
		constexpr int32 Rim = 96;
		for (int32 Step = 0; Step < Rim; ++Step)
		{
			const float A = StoryTau * static_cast<float>(Step) / static_cast<float>(Rim);
			const float B = StoryTau * static_cast<float>(Step + 1) / static_cast<float>(Rim);
			Frame.Line(Centre + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius, Centre + FVector2f(FMath::Cos(B), FMath::Sin(B)) * Radius, 2.0f * Unit, Faded(Wire, 0.85f));
		}
		// The planet is armed region by region.
		constexpr int32 Regions = 40;
		int32 Ready = 0;
		for (int32 Index = 0; Index < Regions; ++Index)
		{
			// Evenly over the sphere.
			const float Latitude = FMath::Asin(1.0f - 2.0f * (static_cast<float>(Index) + 0.5f) / static_cast<float>(Regions));
			const float Longitude = static_cast<float>(Index) * 2.39996323f;
			const float At = 0.75f + (ArmedAt - 0.85f) * Chance(Index + 3100);
			const float Lit = Rise(At, At + 0.12f, Local);
			if (Local >= At) ++Ready;
			FVector2f Spot;
			const float Z = Project(Latitude, Longitude, Spot);
			const float Seen = Z > 0.0f ? 0.45f + 0.55f * Z : 0.12f;
			const float Ring = FMath::Clamp((Local - At) / 0.7f, 0.0f, 1.0f);
			Frame.Glow(Spot, 7.0f * Unit, Faded(Blend(Signal(0.5f), StoryTone(0xFF, 0x8A, 0x64), Lit), Seen));
			if (Lit > 0.0f)
			{
				Frame.Glow(Spot, (20.0f + 24.0f * (1.0f - Ring)) * Unit, Alarm(0.55f * Seen * (0.45f + 0.55f * (1.0f - Ring))));
			}
			if (Lit > 0.0f && Ring < 1.0f)
			{
				for (int32 Step = 0; Step < 14; ++Step)
				{
					const float A = StoryTau * static_cast<float>(Step) / 14.0f;
					const float B = StoryTau * static_cast<float>(Step + 1) / 14.0f;
					Frame.Line(Spot + FVector2f(FMath::Cos(A), FMath::Sin(A)) * 40.0f * Ring * Unit, Spot + FVector2f(FMath::Cos(B), FMath::Sin(B)) * 40.0f * Ring * Unit, 1.8f * Unit, Alarm(Seen * (1.0f - Ring)));
				}
			}
		}
		if (Since > 0.0f && Since < 1.4f)
		{
			Frame.Glow(Centre, Radius * (1.1f + 1.5f * Since), Alarm(0.55f * FMath::Exp(-Since * 2.6f)));
			Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, Alarm(0.16f * FMath::Exp(-Since * 5.0f)));
		}

		// What the terminal says.
		const float Left = W * 0.070f;
		const float Top = H * 0.165f;
		const float Shown = Rise(0.4f, 0.9f, Local);
		Frame.Text(TEXT("PLANETARY FAILSAFE"), FVector2f(Left, Top), 15.0f * Unit, Signal(Shown), 0.0f, 0.0f, true);
		Frame.Text(Ready < Regions ? FString::Printf(TEXT("ARMING  %d%%"), Ready * 100 / Regions) : FString(TEXT("ARMED")), FVector2f(Left, Top + 34.0f * Unit), 15.0f * Unit, Steel(0.85f * Shown), 0.0f, 0.0f, true);
		const float Bar = 420.0f * Unit;
		Frame.Box(FVector2f(Left, Top + 72.0f * Unit), FVector2f(Left + Bar, Top + 76.0f * Unit), Steel(0.22f * Shown));
		Frame.Box(FVector2f(Left, Top + 72.0f * Unit), FVector2f(Left + Bar * static_cast<float>(Ready) / static_cast<float>(Regions), Top + 76.0f * Unit), Faded(Blend(Signal(), Alarm(), Armed), Shown));
		if (CountdownSeconds >= 0.0f)
		{
			// Runs on until the failsafe is armed, then stands.
			const int32 Left2 = static_cast<int32>(CountdownSeconds + FMath::Max(0.0f, ArmedAt - Local));
			const float Stopped = Rise(ArmedAt, ArmedAt + 0.2f, Local);
			Frame.Text(TEXT("OUTBOUND CARRIER IN"), FVector2f(Left, Top + 116.0f * Unit), 13.0f * Unit, Steel(0.75f * Shown), 0.0f, 0.0f, true);
			Frame.Text(FString::Printf(TEXT("%02d:%02d"), Left2 / 60, Left2 % 60), FVector2f(Left, Top + 138.0f * Unit), 62.0f * Unit, Faded(Blend(Bone(), Amber(), Stopped), Shown), 0.0f, 0.0f, true);
			Frame.Text(TEXT("STOPPED"), FVector2f(Left + 262.0f * Unit, Top + 196.0f * Unit), 15.0f * Unit, Amber(Stopped), 0.0f, 0.0f, true);
		}
		const float Lives = Rise(ArmedAt + 0.9f, ArmedAt + 1.7f, Local);
		Frame.Text(TEXT("LIVES ON EREBUS"), FVector2f(Left, Top + 262.0f * Unit), 13.0f * Unit, Steel(0.75f * Lives), 0.0f, 0.0f, true);
		Frame.Text(TEXT("11,407,231"), FVector2f(Left, Top + 284.0f * Unit), 34.0f * Unit, Alarm(Lives), 0.0f, 0.0f, true);
	}

	// ---------------------------------------------------------------------------------------------
	// Level 6: the shelter
	// ---------------------------------------------------------------------------------------------

	void PaintShelter(FAHStoryFrame& Frame, float Local)
	{
		const float W = Frame.Size.X;
		const float H = Frame.Size.Y;
		const float Unit = H / 1080.0f;
		const float Fall = FMath::Clamp((Local - 1.5f) / 3.6f, 0.0f, 1.0f);
		// The ground shakes while it falls.
		const float Quake = 5.0f * Unit * Rise(1.4f, 2.4f, Local) * (1.0f - 0.7f * Rise(4.6f, 6.2f, Local));
		const FVector2f Jolt(FMath::Sin(Local * 43.0f) * Quake, FMath::Sin(Local * 37.0f + 1.0f) * Quake * 0.8f);

		Frame.Fade(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0x10, 0x12, 0x14), StoryTone(0x54, 0x30, 0x1C));
		const FVector2f Foot = FVector2f(W * 0.665f, H * 0.660f) + Jolt;
		const float Heat = 0.75f + 0.25f * FMath::Sin(Local * 3.0f);
		Frame.Glow(Foot - FVector2f(0.0f, H * 0.12f), H * 0.72f, StoryTone(0xF0, 0x88, 0x3C, (0.42f + 0.38f * Fall) * Heat));
		Frame.Glow(Foot - FVector2f(0.0f, H * 0.05f), H * 0.30f, StoryTone(0xFF, 0xD8, 0xA0, (0.25f + 0.55f * Fall) * Heat));
		PaintSkyline(Frame, H * 0.665f + Jolt.Y, H * 0.17f, -300.0f * Unit, 5151, StoryTone(0x2C, 0x1E, 0x18), StoryTone(0x5E, 0x36, 0x20), 0.0f);
		PaintCathedral(Frame, Foot, H * 0.540f, StoryTone(0x12, 0x12, 0x14), StoryTone(0x6A, 0x3C, 0x22), Fall);
		// Pieces that come off it.
		for (int32 Index = 0; Index < 34; ++Index)
		{
			const float From = 1.6f + 3.0f * Chance(Index * 5 + 3300);
			const float Age = Local - From;
			if (Age < 0.0f || Age > 2.2f) continue;
			const float X = (Chance(Index * 5 + 3301) - 0.5f) * 0.62f + (Chance(Index * 5 + 3302) - 0.5f) * 0.20f * Age;
			const float Y = -(0.20f + 0.75f * Chance(Index * 5 + 3303)) * 0.54f + 0.26f * Age * Age;
			if (Y > 0.0f) continue;
			const float Reach = (4.0f + 13.0f * Chance(Index * 5 + 3304)) * Unit;
			const float Turn = Age * (2.0f + 4.0f * Chance(Index + 3380));
			const FVector2f At = Foot + FVector2f(X, Y) * H;
			const FVector2f A(FMath::Cos(Turn) * Reach, FMath::Sin(Turn) * Reach);
			const FVector2f B(-A.Y * 0.7f, A.X * 0.7f);
			Frame.Quad(At - A - B, At + A - B, At + A + B, At - A + B, StoryTone(0x14, 0x10, 0x10));
		}
		// Dust that rolls out from its foot.
		for (int32 Index = 0; Index < 30; ++Index)
		{
			const float From = 1.9f + 2.6f * static_cast<float>(Index) / 30.0f;
			const float Age = Local - From;
			if (Age <= 0.0f) continue;
			const float Side = Index % 2 == 0 ? 1.0f : -1.0f;
			const FVector2f At = Foot + FVector2f(Side * (0.05f + 0.28f * Chance(Index + 3400) + 0.10f * Age), 0.02f - 0.05f * Age * Chance(Index + 3440)) * H;
			PaintPuff(Frame, At, H * (0.045f + 0.060f * Age), StoryTone(0x9A, 0x62, 0x3C, 0.30f * Rise(0.0f, 0.5f, Age) * (1.0f - 0.55f * Rise(1.0f, 3.5f, Age))), Index + 3480);
		}
		Frame.Fade(FVector2f(0.0f, H * 0.655f) + Jolt, FVector2f(W, H), StoryTone(0x4A, 0x2C, 0x1C), StoryTone(0x08, 0x06, 0x06));
		PaintAsh(Frame, Local * 1.6f, 90, StoryTone(0xFF, 0xB0, 0x60, 0.80f));

		// The shelter: a mouth of concrete around the picture, lit from outside.
		const float LeftEdge = W * 0.200f;
		const float RightEdge = W * 0.905f;
		const float Roof = H * 0.150f;
		const FLinearColor Wall = StoryTone(0x0A, 0x0B, 0x0C);
		const FLinearColor Lit = StoryTone(0x5A, 0x36, 0x20);
		Frame.Box(FVector2f(0.0f, 0.0f), FVector2f(W, Roof - H * 0.022f), Wall);
		Frame.Box(FVector2f(0.0f, 0.0f), FVector2f(LeftEdge - H * 0.055f, H), Wall);
		Frame.Box(FVector2f(RightEdge + H * 0.030f, 0.0f), FVector2f(W, H), Wall);
		Frame.Quad(FVector2f(LeftEdge - H * 0.055f, Roof - H * 0.022f), FVector2f(LeftEdge, Roof), FVector2f(LeftEdge, H * 0.715f), FVector2f(LeftEdge - H * 0.055f, H * 0.80f), Wall, Lit, Lit, Wall);
		Frame.Quad(FVector2f(RightEdge, Roof), FVector2f(RightEdge + H * 0.030f, Roof - H * 0.022f), FVector2f(RightEdge + H * 0.030f, H * 0.80f), FVector2f(RightEdge, H * 0.715f), Lit, Wall, Wall, Lit);
		Frame.Quad(FVector2f(LeftEdge - H * 0.055f, Roof - H * 0.022f), FVector2f(RightEdge + H * 0.030f, Roof - H * 0.022f), FVector2f(RightEdge, Roof), FVector2f(LeftEdge, Roof), Wall, Wall, Lit, Lit);
		Frame.Quad(FVector2f(LeftEdge, H * 0.715f), FVector2f(RightEdge, H * 0.715f), FVector2f(W * 0.96f, H), FVector2f(W * 0.02f, H), StoryTone(0x40, 0x27, 0x19), StoryTone(0x40, 0x27, 0x19), StoryTone(0x07, 0x06, 0x06), StoryTone(0x07, 0x06, 0x06));

		// They come in running, stop, and turn round to look.
		for (int32 Who = 1; Who >= 0; --Who)
		{
			const float Delay = Who == 0 ? 0.0f : 0.28f;
			const float Stop = 1.75f + Delay;
			const float Rest = W * (Who == 0 ? 0.330f : 0.440f);
			const float From = W * 0.98f;
			const float T = FMath::Clamp((Local + 0.25f - Delay) / Stop, 0.0f, 1.0f);
			// Even speed, then a short stop.
			const float Along = T < 0.75f ? T * 1.143f : 0.857f + 0.143f * (1.0f - FMath::Pow(1.0f - (T - 0.75f) * 4.0f, 2.0f));
			FEndPerson Person;
			Person.bSoldier = true;
			Person.bRifle = Who == 0;
			Person.Tall = H * (Who == 0 ? 0.335f : 0.312f);
			Person.Wide = Who == 0 ? 1.08f : 0.95f;
			Person.Stride = 1.65f * (1.0f - Rise(0.72f, 1.0f, T));
			Person.Feet = FVector2f(FMath::Lerp(From, Rest, Along), H * (Who == 0 ? 0.738f : 0.726f)) + Jolt * 0.35f;
			Person.Walk = (From - Person.Feet.X) / (PaceOf(1.65f) * Person.Tall) * StoryTau;
			Person.Lean = 0.26f * (1.0f - Rise(0.70f, 1.0f, T));
			Person.Facing = Local < Stop + 0.35f ? -1.0f : 1.0f;
			Person.Light = FVector2f(0.9f, -0.35f);
			Person.Rim = StoryTone(0xFF, 0xB4, 0x6C, 0.75f + 0.25f * Fall);
			Person.Top = StoryTone(0x1C, 0x18, 0x17);
			PaintPerson(Frame, Person);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Backdrops of the chapter's two endings
	// ---------------------------------------------------------------------------------------------

	void PaintLastLight(FAHStoryFrame& Frame, float Local)
	{
		// Once around the planet, slow at first.
		const float Way = FMath::Clamp((Local - 0.8f) / 11.0f, 0.0f, 1.0f);
		const float Burnt = Local < 0.8f ? 0.0f : 0.02f + 3.2f * FMath::Pow(Way, 1.30f);
		PaintColony(Frame, 8.0f + Local, Burnt);
		// What is left keeps burning lower and lower.
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 0.66f * Rise(9.0f, 15.0f, Local)));
	}

	void PaintTransmission(FAHStoryFrame& Frame, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		PaintColony(Frame, 8.0f + Local);
		// The signal runs out from the colony, ring after ring.
		const FVector2f Source(Frame.Size.X * 0.445f, Frame.Size.Y * 0.560f);
		Frame.Glow(Source, 90.0f * Unit, StoryTone(0xC8, 0xF4, 0xFC, 0.75f * Rise(0.0f, 0.5f, Local)));
		for (int32 Ring = 0; Ring < 7; ++Ring)
		{
			const float Age = Local * 0.62f - 0.24f * static_cast<float>(Ring);
			if (Age <= 0.0f) continue;
			const float Reach = Age * 1100.0f * Unit;
			constexpr int32 Steps = 72;
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const float A = StoryTau * static_cast<float>(Step) / static_cast<float>(Steps);
				const float B = StoryTau * static_cast<float>(Step + 1) / static_cast<float>(Steps);
				const FLinearColor Color = StoryTone(0xA8, 0xE8, 0xF6, 0.62f * FMath::Exp(-Age * 0.8f));
				// Bright in front, and a wake behind it.
				const FVector2f OutA(FMath::Cos(A), FMath::Sin(A) * 0.8f);
				const FVector2f OutB(FMath::Cos(B), FMath::Sin(B) * 0.8f);
				const float Wake = FMath::Max(0.0f, Reach - (30.0f + 120.0f * Age) * Unit);
				Frame.Quad(Source + OutA * Reach, Source + OutB * Reach, Source + OutB * Wake, Source + OutA * Wake, Faded(Color, 0.55f), Faded(Color, 0.55f), Faded(Color, 0.0f), Faded(Color, 0.0f));
				Frame.Line(Source + OutA * Reach, Source + OutB * Reach, 2.2f * Unit, Color);
			}
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Death: what lies over the falling camera
	// ---------------------------------------------------------------------------------------------

	void PaintFallen(FAHStoryFrame& Frame, const FAHEndView& View)
	{
		const float Local = View.Time;
		const float W = Frame.Size.X;
		const float H = Frame.Size.Y;
		const float Unit = H / 1080.0f;
		// The hit, then blood at the rim of the eye.
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, StoryTone(0xC8, 0x2A, 0x1C, 0.62f * FMath::Exp(-Local * 6.0f)));
		const float Red = 0.72f * Rise(0.0f, 0.4f, Local);
		const FLinearColor Edge = StoryTone(0x3A, 0x06, 0x04, Red);
		const FVector2f Outer[] = {{0.0f, 0.0f}, {W, 0.0f}, {W, H}, {0.0f, H}};
		const FVector2f Inner[] = {{W * 0.24f, H * 0.26f}, {W * 0.76f, H * 0.26f}, {W * 0.76f, H * 0.74f}, {W * 0.24f, H * 0.74f}};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Next = (Index + 1) % 4;
			Frame.Quad(Outer[Index], Outer[Next], Inner[Next], Inner[Index], Edge, Edge, Faded(Edge, 0.0f), Faded(Edge, 0.0f));
		}
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 0.42f * Rise(0.9f, 3.0f, Local)));
		// Two tries to keep the eyes open.
		float Shut = 0.0f;
		const auto Blink = [&Shut, Local](float At, float Hold, float Depth)
		{
			Shut = FMath::Max(Shut, Depth * Rise(At, At + 0.22f, Local) * (1.0f - Rise(At + 0.22f + Hold, At + 0.75f + Hold, Local)));
		};
		Blink(0.95f, 0.05f, 0.85f);
		Blink(2.05f, 0.18f, 0.92f);
		Shut = FMath::Max(Shut, Rise(3.0f, 3.9f, Local));
		PaintLids(Frame, Shut);
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, Rise(3.7f, 4.0f, Local)));

		const float Name = Rise(1.5f, 2.1f, Local);
		const float Note = Rise(2.2f, 2.9f, Local);
		const float Middle = W * 0.5f;
		const auto Words = [&](const FString& Value, float Y, float Size, const FLinearColor& Color, bool bBold)
		{
			Frame.Text(Value, FVector2f(Middle + 1.5f * Unit, Y + 1.5f * Unit), Size, FLinearColor(0.0f, 0.0f, 0.0f, 0.85f * Color.A), W * 0.8f, 0.5f, bBold);
			Frame.Text(Value, FVector2f(Middle, Y), Size, Color, W * 0.8f, 0.5f, bBold);
		};
		const float Rule = 150.0f * Unit * Rise(1.6f, 2.4f, Local);
		Words(TEXT("MOURNER ACTUAL IS DOWN"), H * 0.405f, 34.0f * Unit, Bone(Name), true);
		Frame.Box(FVector2f(Middle - Rule, H * 0.472f), FVector2f(Middle + Rule, H * 0.472f + 2.0f * Unit), Alarm(0.95f * Name));
		Words(AHEndScenes::GetFallenLine(View.Level), H * 0.492f, 20.0f * Unit, Steel(Note), false);
		Words(TEXT("BACK TO THE LAST CHECKPOINT"), H * 0.868f, 13.0f * Unit, Steel(0.80f * Rise(3.6f, 4.2f, Local)), true);
	}

	// ---------------------------------------------------------------------------------------------
	// The words under a finished level
	// ---------------------------------------------------------------------------------------------

	void PaintLevelWords(FAHStoryFrame& Frame, const FAHEndView& View)
	{
		const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
		const TConstArrayView<FAHEndScene> Scenes = AHEndScenes::GetLevelScenes();
		if (!Levels.IsValidIndex(View.Level) || !Scenes.IsValidIndex(View.Level))
		{
			return;
		}
		const float Unit = Frame.Size.Y / 1080.0f;
		const float Left = Frame.Size.X * 0.070f;
		const float First = Rise(0.6f, 1.2f, View.Time);
		const float Second = Rise(1.3f, 2.0f, View.Time);
		Frame.Fade(FVector2f(0.0f, Frame.Size.Y * 0.60f), Frame.Size, StoryNone, FLinearColor(0.0f, 0.0f, 0.0f, 0.88f));
		const float Y = Frame.Size.Y * 0.752f;
		// The tick draws itself.
		const FVector2f A(Left, Y + 7.0f * Unit);
		const FVector2f B(Left + 8.0f * Unit, Y + 15.0f * Unit);
		const FVector2f C(Left + 24.0f * Unit, Y - 5.0f * Unit);
		const float Short = FMath::Clamp((View.Time - 0.7f) / 0.18f, 0.0f, 1.0f);
		const float Long = FMath::Clamp((View.Time - 0.88f) / 0.30f, 0.0f, 1.0f);
		if (Short > 0.0f) Frame.Line(A, A + (B - A) * Short, 4.0f * Unit, Amber());
		if (Long > 0.0f) Frame.Line(B, B + (C - B) * Long, 4.0f * Unit, Amber());
		Frame.Text(FString::Printf(TEXT("LEVEL %d COMPLETE  /  %s"), View.Level + 1, Levels[View.Level].Name), FVector2f(Left + 42.0f * Unit, Y - 6.0f * Unit), 14.0f * Unit, Amber(First), 0.0f, 0.0f, true);
		Frame.Text(Scenes[View.Level].Line, FVector2f(Left, Y + (28.0f + 10.0f * (1.0f - Second)) * Unit), 31.0f * Unit, Bone(Second), Frame.Size.X * 0.86f);
		const int32 Seconds = FMath::Max(0, static_cast<int32>(View.FinishedSeconds));
		const FString Took = View.FinishedSeconds >= 0.0f ? FString::Printf(TEXT("GOAL REACHED  /  TIME %d:%02d"), Seconds / 60, Seconds % 60) : FString(TEXT("GOAL REACHED"));
		Frame.Text(Took, FVector2f(Left, Y + 88.0f * Unit), 15.0f * Unit, Steel(Rise(1.9f, 2.6f, View.Time)), 0.0f, 0.0f, true);
	}
}

void PaintScene(FAHStoryFrame& Frame, const FAHEndView& View)
{
	Frame.Vertices.Reset();
	Frame.Indices.Reset();
	Frame.Texts.Reset();
	const float Unit = Frame.Size.Y / 1080.0f;
	if (View.Time < 0.0f || (View.Time >= View.Length && View.Picture != EAHEndPicture::Fallen))
	{
		// Out of the game before the picture, and back into it afterwards.
		const float Dark = View.Time < 0.0f ? Rise(-AHEndScenes::LeadSeconds, -0.05f, View.Time) : 1.0f - Rise(0.0f, AHEndScenes::LeaveSeconds, View.Time - View.Length);
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, Dark));
		return;
	}
	switch (View.Picture)
	{
	case EAHEndPicture::Line: PaintLine(Frame, View.Time); break;
	case EAHEndPicture::Survivor: PaintSurvivor(Frame, View.Time); break;
	case EAHEndPicture::Manticore: PaintDrive(Frame, View.Time); break;
	case EAHEndPicture::Doors: PaintDoors(Frame, View.Time); break;
	case EAHEndPicture::Failsafe: PaintFailsafe(Frame, View.Time, View.CountdownSeconds); break;
	case EAHEndPicture::Shelter: PaintShelter(Frame, View.Time); break;
	case EAHEndPicture::LastLight: PaintLastLight(Frame, View.Time); break;
	case EAHEndPicture::Transmission: PaintTransmission(Frame, View.Time); break;
	case EAHEndPicture::Fallen: PaintFallen(Frame, View); break;
	}

	const float Bar = Frame.Size.Y * 0.082f;
	if (AHEndScenes::IsBackdrop(View.Picture))
	{
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f - Rise(0.0f, 0.8f, View.Time)));
	}
	else if (View.Picture != EAHEndPicture::Fallen)
	{
		PaintLevelWords(Frame, View);
		const float Open = Rise(0.0f, 0.6f, View.Time);
		const float Close = 1.0f - Rise(View.Length - 0.55f, View.Length - 0.05f, View.Time);
		Frame.Box(FVector2f(0.0f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f - FMath::Min(Open, Close)));
		for (FAHStoryText& Text : Frame.Texts)
		{
			Text.Color.A *= FMath::Min(Open, Close);
		}
		Frame.Box(FVector2f(0.0f, 0.0f), FVector2f(Frame.Size.X, Bar), StoryBlack);
		Frame.Box(FVector2f(0.0f, Frame.Size.Y - Bar), Frame.Size, StoryBlack);
	}
	Frame.Text(View.Hint, FVector2f(Frame.Size.X * 0.930f, Frame.Size.Y - Bar * 0.5f - 10.0f * Unit), 13.0f * Unit, Steel(0.70f), 0.0f, 1.0f, true);
}
}

void AHEndScenePainter::Paint(FAHStoryFrame& Frame, const FAHEndView& View)
{
	AHEndArt::PaintScene(Frame, View);
}
