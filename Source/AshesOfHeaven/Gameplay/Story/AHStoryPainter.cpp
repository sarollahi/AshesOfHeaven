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

	/** The camera of Scripts/art/RenderColony.py, which prints these numbers as "ground". One unit is a hundred metres. */
	namespace ColonyCamera
	{
		const FVector3f Eye(-1.5f, -17.5f, 6.4f);
		const FVector3f Forward(0.10211f, 0.95982f, -0.26140f);
		const FVector3f Right(0.99439f, -0.10579f, 0.0f);
		const FVector3f Up(0.02765f, 0.25993f, 0.96523f);
		/** Half as wide as the picture, one unit in front of the camera. */
		constexpr float Reach = 0.6f;
		constexpr float Shape = 16.0f / 9.0f;

		/** Where a point of the city is in the picture, and how far away. */
		bool Project(const FVector3f& Point, FVector2f& Place, float& Depth)
		{
			const FVector3f Offset = Point - Eye;
			Depth = Offset | Forward;
			if (Depth < 1.0f) return false;
			Place = FVector2f(0.5f + 0.5f * (Offset | Right) / (Depth * Reach), 0.5f - 0.5f * Shape * (Offset | Up) / (Depth * Reach));
			return Place.X > 0.0f && Place.X < 1.0f && Place.Y > 0.0f && Place.Y < 1.0f;
		}

		constexpr float Horizon = 48.0f;

		/** Which ground is seen at a place in the picture. The sky counts as the ground at the horizon. */
		FVector2f GetGround(const FVector2f& Place)
		{
			const FVector3f Ray = Forward + Right * ((2.0f * Place.X - 1.0f) * Reach) + Up * ((1.0f - 2.0f * Place.Y) * Reach / Shape);
			const float ToHorizon = (Horizon - Eye.Y) / Ray.Y;
			const float Far = Ray.Z < 0.0f ? FMath::Min(ToHorizon, -Eye.Z / Ray.Z) : ToHorizon;
			return FVector2f(Eye.X + Ray.X * Far, Eye.Y + Ray.Y * Far);
		}
	}

	/** One district of the colony. They lie in rows, as the towers in the picture do. */
	struct FStoryDistrict
	{
		FVector2f At;
		/** When it stops answering; never for the ones that hold. */
		float Lost = 1000.0f;
		bool bBurns = false;
		bool bNine = false;

		static FIntPoint Find(const FVector2f& Ground)
		{
			return FIntPoint(FMath::FloorToInt((Ground.X + 21.3f) / 4.6f), FMath::FloorToInt((Ground.Y + 16.6f) / 5.2f));
		}

		/** The Veil comes from the far left. What lies on the right behind District Nine still holds. */
		static float GetFront(const FVector2f& Ground) { return Ground.X - 0.35f * (Ground.Y - 5.0f); }
		static float GetFall(const FVector2f& Ground) { return 1.5f + FMath::Max(0.0f, GetFront(Ground) + 22.0f) * 0.255f; }

		explicit FStoryDistrict(const FIntPoint& Cell)
			: At(-19.0f + 4.6f * static_cast<float>(Cell.X), -14.0f + 5.2f * static_cast<float>(Cell.Y))
			, bNine(Cell == FIntPoint(5, 4))
		{
			const int32 Seed = Cell.X * 31 + Cell.Y * 7 + 900;
			if (GetFront(At) < 5.0f && !bNine)
			{
				Lost = GetFall(At) + 0.9f * Chance(Seed);
			}
			bBurns = Chance(Seed + 400) < 0.72f;
		}

		/** 1 with all of its light, 0 without. It flickers before it goes. */
		float GetLife(float Local) const
		{
			const float Since = Local - Lost;
			if (Since < -0.55f) return 1.0f;
			if (Since < 0.0f) return FMath::Frac(Since * 6.5f) > 0.45f ? 0.95f : 0.25f;
			return FMath::Max(0.0f, 0.4f - Since * 1.8f);
		}
	};

	void PaintNetwork(FAHStoryFrame& Frame, float Local)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		const FStoryPan Pan(Frame.Size, FVector2f(0.55f, 0.42f), 1.02f + 0.011f * Local);

		// The same city three times: with its lights, without them, and burning. Each district goes at its own time.
		struct FSeen
		{
			FIntPoint Cell;
			/** The sky has no districts, it follows the front. */
			float Sky = 0.0f;
			float Fall = 0.0f;
			float Holds = 0.0f;
		};
		static const TArray<FSeen> Net = []()
		{
			TArray<FSeen> Made;
			Made.Reserve(StoryNetPoints);
			for (int32 Point = 0; Point < StoryNetPoints; ++Point)
			{
				FVector2f Ground = ColonyCamera::GetGround(GetNetPlace(Point));
				FSeen& Here = Made.AddDefaulted_GetRef();
				Here.Sky = Rise(22.0f, 40.0f, Ground.Y);
				Here.Fall = FStoryDistrict::GetFall(Ground);
				Here.Holds = Rise(-2.0f, 12.0f, FStoryDistrict::GetFront(Ground));
				// Nobody drew the borders of a district with a ruler.
				const FVector3f Spot(Ground * 0.45f, 3.0f);
				Ground = Ground + FVector2f(SmoothNoise(Spot) - 0.5f, SmoothNoise(Spot + FVector3f(17.0f, 5.0f, 9.0f)) - 0.5f) * 4.0f;
				Here.Cell = FStoryDistrict::Find(Ground);
			}
			return Made;
		}();
		TArray<FLinearColor> Dark;
		TArray<FLinearColor> Fire;
		Dark.Reserve(StoryNetPoints);
		Fire.Reserve(StoryNetPoints);
		for (const FSeen& Here : Net)
		{
			const FStoryDistrict District(Here.Cell);
			const float Since = Local - Here.Fall;
			const float SkyDark = Rise(-0.5f, 3.5f, Since) * (1.0f - Here.Holds);
			const float SkyFire = Rise(0.5f, 5.5f, Since) * (1.0f - Here.Holds);
			Dark.Add(FLinearColor(1.0f, 1.0f, 1.0f, FMath::Lerp(1.0f - District.GetLife(Local), SkyDark, Here.Sky)));
			Fire.Add(FLinearColor(1.0f, 1.0f, 1.0f, FMath::Lerp(District.bBurns ? Rise(0.25f, 3.2f, Local - District.Lost) : 0.0f, SkyFire, Here.Sky)));
		}
		PaintImage(Frame, EAHStoryImage::ColonyLit, Pan);
		PaintNet(Frame, EAHStoryImage::ColonyDark, Pan, Dark);
		PaintNet(Frame, EAHStoryImage::ColonyFire, Pan, Fire);

		// The network that watches over it: a mast in every district and the links between them.
		struct FMast
		{
			FStoryDistrict District;
			FVector2f Head;
			float Clear = 0.0f;
			float Near = 1.0f;
		};
		constexpr float MastHeight = 2.7f;
		TArray<FMast> Masts;
		for (int32 Row = 0; Row <= 8; ++Row)
		{
			for (int32 Column = -1; Column <= 10; ++Column)
			{
				const FStoryDistrict District(FIntPoint(Column, Row));
				FVector2f Place;
				float Depth = 0.0f;
				if (!ColonyCamera::Project(FVector3f(District.At, MastHeight), Place, Depth)) continue;
				Masts.Add({District, Pan.At(Place), 1.0f - Rise(24.0f, 50.0f, Depth), 24.0f / Depth});
			}
		}
		for (int32 A = 0; A < Masts.Num(); ++A)
		{
			for (int32 B = A + 1; B < Masts.Num(); ++B)
			{
				if ((Masts[A].District.At - Masts[B].District.At).SizeSquared() > 30.0f) continue;
				const float Both = FMath::Min(Masts[A].District.GetLife(Local), Masts[B].District.GetLife(Local)) * FMath::Min(Masts[A].Clear, Masts[B].Clear);
				if (Both < 0.02f) continue;
				Frame.Line(Masts[A].Head, Masts[B].Head, 1.1f * Unit, Signal(0.34f * Both));
				const FVector2f Spot = FMath::Lerp(Masts[A].Head, Masts[B].Head, FMath::Frac(Local * 0.6f + Chance(A * 57 + B)));
				Frame.Glow(Spot, 5.0f * Unit, Bone(0.8f * Both));
			}
		}
		for (const FMast& Mast : Masts)
		{
			const float Since = Local - Mast.District.Lost;
			const float Lit = Mast.District.GetLife(Local);
			if (Since > -0.55f && Since < 1.8f)
			{
				const float Flash = Since < 0.0f ? 0.8f : FMath::Max(0.0f, 1.0f - Since / 1.8f);
				Frame.Glow(Mast.Head, 70.0f * Unit * Mast.Near, Alarm(0.60f * Flash * Mast.Clear));
				Frame.Glow(Mast.Head, 10.0f * Unit * Mast.Near, Alarm(Flash * Mast.Clear));
			}
			else if (Lit > 0.05f)
			{
				const float Pulse = 0.75f + 0.25f * FMath::Sin(Local * 3.0f + Mast.District.At.X);
				Frame.Glow(Mast.Head, (Mast.District.bNine ? 60.0f : 26.0f) * Unit * Mast.Near, Faded(Mast.District.bNine ? Amber() : Signal(), 0.40f * Lit * Mast.Clear * Pulse));
				Frame.Glow(Mast.Head, 6.0f * Unit * Mast.Near, Faded(Bone(), Lit * Mast.Clear));
			}
		}

		// Its name, once it is the only one left on that side.
		const float Named = Rise(7.2f, 8.2f, Local);
		const FMast* Nine = Masts.FindByPredicate([](const FMast& Mast) { return Mast.District.bNine; });
		if (Named > 0.0f && Nine)
		{
			const FVector2f Knee = Nine->Head + FVector2f(46.0f, -58.0f) * Unit;
			const FVector2f End = Knee + FVector2f(272.0f * Named, 0.0f) * Unit;
			Frame.Box(Knee + FVector2f(-4.0f, -50.0f) * Unit, Knee + FVector2f(280.0f * Named, 36.0f) * Unit, StoryTone(0x06, 0x09, 0x0C, 0.72f * Named));
			Frame.Line(Nine->Head + FVector2f(7.0f, -9.0f) * Unit, Knee, 1.6f * Unit, Amber(Named));
			Frame.Line(Knee, End, 1.6f * Unit, Amber(Named));
			Frame.Text(TEXT("DISTRICT NINE"), Knee + FVector2f(4.0f, -42.0f) * Unit, 20.0f * Unit, Bone(Named), 0.0f, 0.0f, true);
			Frame.Text(TEXT("EVACUATION ROUTE OPEN"), Knee + FVector2f(4.0f, 8.0f) * Unit, 12.5f * Unit, Amber(Named), 0.0f, 0.0f, true);
		}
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
			StoryNone, FLinearColor(0.0f, 0.0f, 0.0f, 0.50f), FLinearColor(0.0f, 0.0f, 0.0f, 0.50f), StoryNone);
		Frame.Box(FVector2f(Frame.Size.X * 0.66f, 0.0f), Frame.Size, FLinearColor(0.0f, 0.0f, 0.0f, 0.50f));

		const float NameAt = AHOpeningStory::GetFirstAt(Scene.Picture);
		const float Name = Rise(NameAt, NameAt + 0.65f, Local);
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
		const float FirstAt = AHOpeningStory::GetFirstAt(Scene.Picture);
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
	Frame.Clear();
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
	case EAHStoryPicture::Lucian:
	case EAHStoryPicture::Maya:
	case EAHStoryPicture::Sael:
	case EAHStoryPicture::Ivo: bSquad = true; break;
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

void FAHStoryFrame::Clear()
{
	Layers.Reset();
	Vertices.Reset();
	Indices.Reset();
	Texts.Reset();
}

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
