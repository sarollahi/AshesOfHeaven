#include "Gameplay/UI/AHLevelPainter.h"

#include "Gameplay/UI/AHUIPalette.h"

namespace AHLevelArt
{
namespace
{
	float Ease(float From, float To, float Value)
	{
		const float X = FMath::Clamp((Value - From) / FMath::Max(0.0001f, To - From), 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}

	FLinearColor Tone(const FLinearColor& Color, float Alpha)
	{
		return FLinearColor(Color.R, Color.G, Color.B, Alpha);
	}

	/** With a shadow, because behind these words can be a bright wall. */
	void Words(FAHStoryFrame& Frame, const FString& Value, const FVector2f& At, float FontSize, const FLinearColor& Color, float Width, float Align)
	{
		const float Drop = FMath::Max(1.0f, FontSize * 0.07f);
		Frame.Text(Value, At + FVector2f(Drop, Drop), FontSize, FLinearColor(0.0f, 0.0f, 0.0f, 0.8f * Color.A), Width, Align, true);
		Frame.Text(Value, At, FontSize, Color, Width, Align, true);
	}

	/** Dark in the middle and nothing at the rim, so that the words stand out and the fight stays visible. */
	void Band(FAHStoryFrame& Frame, float Top, float Bottom, float Alpha, float Unit)
	{
		const float Middle = Frame.Size.X * 0.5f;
		const float X[] = {Middle - 700.0f * Unit, Middle - 330.0f * Unit, Middle + 330.0f * Unit, Middle + 700.0f * Unit};
		const float Y[] = {Top - 34.0f * Unit, Top + 34.0f * Unit, Bottom - 34.0f * Unit, Bottom + 34.0f * Unit};
		const auto Shade = [&](int32 Column, int32 Row)
		{
			return Tone(AHUIPalette::Ink, (Column == 1 || Column == 2) && (Row == 1 || Row == 2) ? Alpha : 0.0f);
		};
		for (int32 Row = 0; Row < 3; ++Row)
		{
			for (int32 Column = 0; Column < 3; ++Column)
			{
				Frame.Quad(FVector2f(X[Column], Y[Row]), FVector2f(X[Column + 1], Y[Row]), FVector2f(X[Column + 1], Y[Row + 1]), FVector2f(X[Column], Y[Row + 1]),
					Shade(Column, Row), Shade(Column + 1, Row), Shade(Column + 1, Row + 1), Shade(Column, Row + 1));
			}
		}
	}

	/** One bar for each level: done, the part of this one that is done, and still to come. */
	void Bars(FAHStoryFrame& Frame, const FVector2f& From, float Width, float Height, float Gap, int32 Done, float Part, float Alpha)
	{
		for (int32 Index = 0; Index < AHCampaignLevels::GetLevels().Num(); ++Index)
		{
			const FVector2f Min(From.X + (Width + Gap) * static_cast<float>(Index), From.Y);
			const FVector2f Max = Min + FVector2f(Width, Height);
			Frame.Box(Min, Max, Tone(Index == Done ? AHUIPalette::Bone : AHUIPalette::Cool, Alpha * (Index == Done ? 0.42f : 0.26f)));
			const float Filled = Index < Done ? 1.0f : Index == Done ? Part : 0.0f;
			if (Filled > 0.0f)
			{
				Frame.Box(Min, FVector2f(FMath::Lerp(Min.X, Max.X, Filled), Max.Y), Tone(AHUIPalette::Amber, Alpha));
			}
		}
	}

	void CentredBars(FAHStoryFrame& Frame, float Y, int32 Done, float Part, float Alpha, float Unit)
	{
		const float Count = static_cast<float>(AHCampaignLevels::GetLevels().Num());
		const float Whole = (Count * 46.0f + (Count - 1.0f) * 8.0f) * Unit;
		Bars(Frame, FVector2f((Frame.Size.X - Whole) * 0.5f, Y), 46.0f * Unit, 4.0f * Unit, 8.0f * Unit, Done, Part, Alpha);
	}

	void Check(FAHStoryFrame& Frame, const FVector2f& Centre, float Drawn, float Alpha, float Unit)
	{
		const FVector2f A = Centre + FVector2f(-13.0f, 1.0f) * Unit;
		const FVector2f B = Centre + FVector2f(-4.0f, 11.0f) * Unit;
		const FVector2f C = Centre + FVector2f(15.0f, -12.0f) * Unit;
		const FLinearColor Color = Tone(AHUIPalette::Amber, Alpha);
		const float Short = FMath::Clamp(Drawn * 3.0f, 0.0f, 1.0f);
		const float Long = FMath::Clamp((Drawn - 0.33f) * 1.5f, 0.0f, 1.0f);
		if (Short > 0.0f) Frame.Line(A, A + (B - A) * Short, 4.5f * Unit, Color);
		if (Long > 0.0f) Frame.Line(B, B + (C - B) * Long, 4.5f * Unit, Color);
	}

	FString Numbered(int32 Level)
	{
		return FString::Printf(TEXT("LEVEL %d OF %d"), Level + 1, AHCampaignLevels::GetLevels().Num());
	}

	void PaintCard(FAHStoryFrame& Frame, const FAHLevelView& View, float Unit)
	{
		const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
		const bool bComplete = View.Card == EAHLevelCard::Complete;
		const FAHCampaignLevel& Level = Levels[View.CardLevel];
		const float Length = FAHLevelBanner::GetLength(View.Card);
		const float Alpha = Ease(0.0f, 0.35f, View.CardTime) * (1.0f - Ease(Length - 0.6f, Length, View.CardTime));
		const float Later = Alpha * Ease(0.35f, 0.9f, View.CardTime);
		const float Middle = Frame.Size.X * 0.5f;
		// Under the compass, or under the title of the finished chapter.
		const float Top = (View.bChapterOver ? 418.0f : 118.0f) * Unit;
		const float Drift = 10.0f * (1.0f - Ease(0.0f, 0.6f, View.CardTime));
		const float Wide = Frame.Size.X * 0.8f;

		const auto Line = [&](const FString& Value, float Y, float Size, const FLinearColor& Color, float Presence, bool bBold)
		{
			const FVector2f At(Middle, Top + (Y + Drift) * Unit);
			if (bBold) Words(Frame, Value, At, Size * Unit, Tone(Color, Presence), Wide, 0.5f);
			else Frame.Text(Value, At, Size * Unit, Tone(Color, Presence), Wide, 0.5f, false);
		};
		Band(Frame, Top, Top + 226.0f * Unit, 0.62f * Alpha, Unit);
		if (bComplete)
		{
			Check(Frame, FVector2f(Middle, Top + 30.0f * Unit), Ease(0.25f, 0.8f, View.CardTime), Alpha, Unit);
			Line(FString::Printf(TEXT("LEVEL %d COMPLETE"), View.CardLevel + 1), 54.0f, 15.0f, AHUIPalette::Amber, Alpha, true);
			Line(Level.Name, 80.0f, 34.0f, AHUIPalette::Bone, Alpha, true);
			const int32 Seconds = FMath::Max(0, static_cast<int32>(View.FinishedSeconds));
			Line(View.FinishedSeconds >= 0.0f ? FString::Printf(TEXT("GOAL REACHED  /  TIME %d:%02d"), Seconds / 60, Seconds % 60) : FString(TEXT("GOAL REACHED")),
				144.0f, 15.0f, AHUIPalette::Cool, Later, false);
			CentredBars(Frame, Top + 190.0f * Unit, View.CardLevel, Ease(0.6f, 1.5f, View.CardTime), Later, Unit);
			return;
		}
		CentredBars(Frame, Top + 8.0f * Unit, View.CardLevel, 0.0f, Later, Unit);
		Line(Numbered(View.CardLevel), 26.0f, 15.0f, AHUIPalette::Amber, Alpha, true);
		Line(Level.Name, 52.0f, 38.0f, AHUIPalette::Bone, Alpha, true);
		const float Rule = 170.0f * Unit * Ease(0.2f, 0.9f, View.CardTime);
		Frame.Box(FVector2f(Middle - Rule, Top + 122.0f * Unit), FVector2f(Middle + Rule, Top + 123.5f * Unit), Tone(AHUIPalette::Amber, 0.8f * Alpha));
		Line(FString(TEXT("GOAL:  ")) + Level.Goal, 136.0f, 19.0f, AHUIPalette::Bone, Later, false);
		Line(FString(TEXT("ENDS AT:  ")) + Level.End, 180.0f, 13.0f, AHUIPalette::Cool, Alpha * Ease(0.8f, 1.4f, View.CardTime), true);
	}
}

void PaintFrame(FAHStoryFrame& Frame, const FAHLevelView& View)
{
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	const float Unit = Frame.Size.Y / 1080.0f;
	if (Levels.IsValidIndex(View.Level))
	{
		// Under the objective, on its left edge.
		Words(Frame, Numbered(View.Level) + TEXT("  /  ") + Levels[View.Level].Name, FVector2f(52.0f, 90.0f) * Unit, 12.0f * Unit, Tone(AHUIPalette::Bone, 0.95f), 0.0f, 0.0f);
		const float Part = static_cast<float>(View.Step - 1) / static_cast<float>(FMath::Max(1, View.StepCount));
		Bars(Frame, FVector2f(52.0f, 115.0f) * Unit, 26.0f * Unit, 3.0f * Unit, 5.0f * Unit, View.Level, Part, 0.95f);
	}
	if (View.Card != EAHLevelCard::None && Levels.IsValidIndex(View.CardLevel))
	{
		PaintCard(Frame, View, Unit);
	}
	else if (View.bChapterOver)
	{
		const float Top = 418.0f * Unit;
		Words(Frame, FString::Printf(TEXT("ALL %d LEVELS COMPLETE"), Levels.Num()), FVector2f(Frame.Size.X * 0.5f, Top + 8.0f * Unit), 15.0f * Unit, Tone(AHUIPalette::Amber, 1.0f), 0.0f, 0.5f);
		CentredBars(Frame, Top + 46.0f * Unit, Levels.Num(), 0.0f, 1.0f, Unit);
	}
}
}

void AHLevelPainter::Paint(FAHStoryFrame& Frame, const FAHLevelView& View)
{
	AHLevelArt::PaintFrame(Frame, View);
}
