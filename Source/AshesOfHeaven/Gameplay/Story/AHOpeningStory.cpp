#include "Gameplay/Story/AHOpeningStory.h"

namespace
{
	const FAHStoryScene StoryScenes[] =
	{
		{EAHStoryPicture::Colony, TEXT("EREBUS"),
			TEXT("Erebus was a human colony."),
			TEXT("Districts, a transit line, and a fleet in orbit to defend them."),
			3.5f, 10.0f, TEXT("Environment.Transit")},
		{EAHStoryPicture::Network, TEXT("DEFENSE NETWORK"),
			TEXT("Then came the Veil."),
			TEXT("The colony's defense network is falling silent, district by district."),
			2.7f, 9.0f, TEXT("Environment.Cathedral")},
		{EAHStoryPicture::Street, TEXT("DISTRICT NINE"),
			TEXT("District Nine is the last line between the Veil and the evacuation route."),
			TEXT(""),
			0.0f, 7.5f, TEXT("Environment.Erebus")},
		{EAHStoryPicture::Station, TEXT("TRANSIT NORTH"),
			TEXT("The station beneath it should be carrying civilians out."),
			TEXT(""),
			0.0f, 6.5f, TEXT("Environment.Transit")},
		{EAHStoryPicture::Lucian, TEXT("MOURNER ACTUAL"),
			TEXT("LUCIAN VALE"),
			TEXT("This is you. You lead the survivors. Your orders can save lives; their cost stays with you."),
			2.0f, 10.8f, TEXT("Environment.Transit")},
		{EAHStoryPicture::Maya, TEXT("COMBAT ENGINEER"),
			TEXT("MAYA SERRIN"),
			TEXT("Your squadmate, and the voice that challenges an order when people disappear behind the numbers."),
			2.0f, 9.4f, TEXT("Environment.Transit")},
		{EAHStoryPicture::Sael, TEXT("DEFENSE FLEET"),
			TEXT("ADMIRAL SAEL VAREK"),
			TEXT("Your link to orbit. He tells you only what he thinks you need."),
			2.9f, 8.6f, TEXT("Environment.Transit")},
		{EAHStoryPicture::Ivo, TEXT("MANTICORE PILOT"),
			TEXT("IVO REN"),
			TEXT("Your ride through the collapse. He keeps the channel human while the world comes apart."),
			2.0f, 9.2f, TEXT("Environment.Transit")},
		{EAHStoryPicture::Fall, TEXT(""),
			TEXT("An attack leaves you unconscious in the ruins."),
			TEXT("Maya is the one who finds you."),
			5.4f, 10.0f, TEXT("")},
	};

	struct FStoryMove
	{
		FVector From;
		FVector To;
		FRotator Start;
		FRotator End;
	};
}

namespace AHOpeningStory
{
	TConstArrayView<FAHStoryScene> GetScenes()
	{
		return StoryScenes;
	}

	float GetSceneStart(int32 Scene)
	{
		float Start = 0.0f;
		for (int32 Index = 0; Index < Scene && Index < GetScenes().Num(); ++Index)
		{
			Start += StoryScenes[Index].Length;
		}
		return Start;
	}

	float GetLength()
	{
		return GetSceneStart(GetScenes().Num());
	}

	bool FindScene(float Time, int32& OutScene, float& OutLocal)
	{
		// Added up exactly as in GetSceneStart, or "Next" lands on the last moment of the scene it leaves.
		float Start = 0.0f;
		for (int32 Index = 0; Index < GetScenes().Num(); ++Index)
		{
			const float End = Start + StoryScenes[Index].Length;
			if (Time < End)
			{
				OutScene = Index;
				OutLocal = FMath::Max(0.0f, Time - Start);
				return true;
			}
			Start = End;
		}
		OutScene = INDEX_NONE;
		OutLocal = 0.0f;
		return false;
	}

	float GetFirstAt(EAHStoryPicture Picture)
	{
		// After the blow nobody speaks at once.
		return Picture == EAHStoryPicture::Fall ? 1.7f : GetShot(Picture)[0] != 0 ? 0.35f : 0.7f;
	}

	const TCHAR* GetShot(EAHStoryPicture Picture)
	{
		switch (Picture)
		{
		case EAHStoryPicture::Lucian: return TEXT("Lucian");
		case EAHStoryPicture::Maya: return TEXT("Maya");
		case EAHStoryPicture::Sael: return TEXT("Sael");
		case EAHStoryPicture::Ivo: return TEXT("Ivo");
		default: return TEXT("");
		}
	}

	void GetCamera(EAHStoryPicture Picture, float Local, float Length, FVector& OutLocation, FRotator& OutRotation)
	{
		static const FStoryMove StreetMove = {FVector(-1500.0, -180.0, 364.0), FVector(-950.0, -120.0, 214.0), FRotator(-9.0, 6.0, 0.0), FRotator(-1.0, 2.0, 0.0)};
		static const FStoryMove StationMove = {FVector(350.0, 380.0, 124.0), FVector(950.0, 240.0, 154.0), FRotator(5.0, -16.0, 0.0), FRotator(7.0, -10.0, 0.0)};
		// Eye height to the ground, over on one side.
		static const FStoryMove FallMove = {FVector(-650.0, -60.0, 172.0), FVector(-600.0, -20.0, 30.0), FRotator(2.0, 3.0, 0.0), FRotator(9.0, 14.0, 68.0)};

		float Along = FMath::Clamp(Local / FMath::Max(0.1f, Length), 0.0f, 1.0f);
		const FStoryMove* Move = &StreetMove;
		if (Picture == EAHStoryPicture::Station)
		{
			Move = &StationMove;
		}
		else if (Picture == EAHStoryPicture::Fall)
		{
			Move = &FallMove;
			// Still for a moment, then down with a small bounce.
			const float Drop = FMath::Clamp((Local - 0.55f) / 0.75f, 0.0f, 1.0f);
			const float Bounce = Local > 1.3f ? FMath::Exp(-(Local - 1.3f) * 7.0f) * FMath::Sin((Local - 1.3f) * 16.0f) * 0.07f : 0.0f;
			Along = Drop * Drop - FMath::Abs(Bounce);
		}
		OutLocation = FMath::Lerp(Move->From, Move->To, static_cast<double>(Along));
		OutRotation = FRotator(
			FMath::Lerp(Move->Start.Pitch, Move->End.Pitch, static_cast<double>(Along)),
			FMath::Lerp(Move->Start.Yaw, Move->End.Yaw, static_cast<double>(Along)),
			FMath::Lerp(Move->Start.Roll, Move->End.Roll, static_cast<double>(Along)));
		// The breath of someone holding the camera, and the shake of what hits next to it.
		const float Shake = Picture == EAHStoryPicture::Fall ? FMath::Exp(-Local * 1.9f) * 3.2f : 0.0f;
		OutRotation.Pitch += FMath::Sin(Local * 0.9f) * 0.25f + FMath::Sin(Local * 41.0f) * Shake;
		OutRotation.Yaw += FMath::Sin(Local * 0.6f + 1.0f) * 0.3f + FMath::Sin(Local * 53.0f + 2.0f) * Shake;
	}
}
