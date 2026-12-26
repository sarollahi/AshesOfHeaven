#include "Gameplay/Story/AHEndScenePainter.h"

#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Story/AHStoryShapes.h"

// A name of its own: unity builds merge files.
namespace AHEndArt
{
using namespace AHStoryArt;
namespace
{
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
	// Level 5: the countdown in the corner of the scene runs on until the failsafe is armed
	// ---------------------------------------------------------------------------------------------

	void PaintStoppedClock(FAHStoryFrame& Frame, float Local, float CountdownSeconds)
	{
		const float Unit = Frame.Size.Y / 1080.0f;
		const float Stop = AHEndScenes::GetLevelScenes()[4].LoudAt;
		const float Stands = CountdownSeconds >= 0.0f ? CountdownSeconds : 187.0f;
		const int32 Seconds = FMath::FloorToInt(Stands + FMath::Max(0.0f, Stop - Local));
		const bool bArmed = Local >= Stop;
		const float Shown = Rise(0.5f, 1.0f, Local);
		// It is struck once when it stops.
		const float Struck = bArmed ? FMath::Exp(-(Local - Stop) * 3.5f) : 0.0f;
		const float Left = Frame.Size.X * 0.070f;
		const float Y = Frame.Size.Y * 0.150f;
		const FLinearColor Color = bArmed ? Blend(Signal(Shown), Bone(Shown), Struck) : Alarm(Shown);
		Frame.Quad(FVector2f(0.0f, Y - 60.0f * Unit), FVector2f(Left + 520.0f * Unit, Y - 60.0f * Unit), FVector2f(Left + 520.0f * Unit, Y + 170.0f * Unit), FVector2f(0.0f, Y + 170.0f * Unit),
			FLinearColor(0.0f, 0.0f, 0.0f, 0.55f * Shown), StoryNone, StoryNone, FLinearColor(0.0f, 0.0f, 0.0f, 0.55f * Shown));
		Frame.Text(TEXT("PLANETARY FAILSAFE"), FVector2f(Left, Y), 14.0f * Unit, Steel(Shown), 0.0f, 0.0f, true);
		Frame.Text(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60), FVector2f(Left, Y + 22.0f * Unit), (58.0f + 5.0f * Struck) * Unit, Color, 0.0f, 0.0f, true);
		Frame.Text(bArmed ? TEXT("ARMED  /  COUNTDOWN STOPPED") : TEXT("COUNTDOWN RUNNING"), FVector2f(Left, Y + 108.0f * Unit), 14.0f * Unit, Color, 0.0f, 0.0f, true);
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
		// Only as dark as the words need it: the scene behind them is what the player came for.
		Frame.Fade(FVector2f(0.0f, Frame.Size.Y * 0.64f), Frame.Size, StoryNone, FLinearColor(0.0f, 0.0f, 0.0f, 0.80f));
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
	case EAHEndPicture::Failsafe: PaintStoppedClock(Frame, View.Time, View.CountdownSeconds); break;
	case EAHEndPicture::LastLight: PaintLastLight(Frame, View.Time); break;
	case EAHEndPicture::Transmission: PaintTransmission(Frame, View.Time); break;
	case EAHEndPicture::Fallen: PaintFallen(Frame, View); break;
	// The other levels end with what the camera sees.
	default: break;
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
