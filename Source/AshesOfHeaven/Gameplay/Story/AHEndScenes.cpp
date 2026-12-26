#include "Gameplay/Story/AHEndScenes.h"

namespace AHEndScenes
{
	namespace
	{
		constexpr FAHEndScene LevelScenes[] = {
			{EAHEndPicture::Line, TEXT("The line held. The survivors are on their way out."), 6.2f, 0.0f},
			{EAHEndPicture::Survivor, TEXT("They are not invading. They are converting us."), 6.2f, 0.0f},
			{EAHEndPicture::Manticore, TEXT("You are across. Ivo has the Manticore moving."), 6.0f, 0.0f},
			{EAHEndPicture::Doors, TEXT("The Cathedral is open. You are inside."), 6.0f, 2.6f},
			{EAHEndPicture::Failsafe, TEXT("The failsafe is armed. The countdown has stopped."), 6.6f, 3.4f},
			{EAHEndPicture::Shelter, TEXT("You reached the shelter. Maya is with you."), 6.4f, 1.9f}};

		constexpr const TCHAR* FallenLines[] = {
			TEXT("Without you the line breaks before the survivors are out."),
			TEXT("Nobody hears what the survivor has seen."),
			TEXT("The Manticore waits on the far side of the battlefield."),
			TEXT("The doors of the Cathedral stay shut."),
			TEXT("The countdown runs on, and nobody stops it."),
			TEXT("Maya is still looking back for you.")};
	}

	TConstArrayView<FAHEndScene> GetLevelScenes()
	{
		return LevelScenes;
	}

	const TCHAR* GetShot(EAHEndPicture Picture)
	{
		switch (Picture)
		{
		case EAHEndPicture::Line: return TEXT("Line");
		case EAHEndPicture::Survivor: return TEXT("Survivor");
		case EAHEndPicture::Manticore: return TEXT("Manticore");
		case EAHEndPicture::Doors: return TEXT("Doors");
		case EAHEndPicture::Failsafe: return TEXT("Failsafe");
		case EAHEndPicture::Shelter: return TEXT("Shelter");
		default: return TEXT("");
		}
	}

	const TCHAR* GetFallenLine(int32 Level)
	{
		return Level >= 0 && Level < static_cast<int32>(UE_ARRAY_COUNT(FallenLines)) ? FallenLines[Level] : TEXT("");
	}

	void GetFall(float Local, float Side, float Drop, FVector& OutOffset, FRotator& OutTurn)
	{
		// The knees give way first, then the body goes over; it lands, lifts a little and lies still.
		const float Knees = FMath::Clamp(Local / 0.55f, 0.0f, 1.0f);
		const float Over = FMath::Clamp((Local - 0.35f) / 0.65f, 0.0f, 1.0f);
		const float Landed = FMath::Max(0.0f, Local - 1.0f);
		const float Lift = FMath::Exp(-Landed * 6.0f) * FMath::Abs(FMath::Sin(Landed * 12.0f)) * 0.07f;
		const float Down = FMath::Clamp(Knees * Knees * 0.42f + Over * Over * 0.58f - Lift, 0.0f, 1.0f);
		const float Lean = Over * Over * (3.0f - 2.0f * Over);
		// The breath gets slower and stops.
		const float Breath = FMath::Exp(-Local * 0.45f) * FMath::Sin(Local * 3.1f);
		const float Shake = FMath::Exp(-Local * 5.0f) * 2.4f + FMath::Exp(-Landed * 7.0f) * (Landed > 0.0f ? 1.6f : 0.0f);
		OutOffset = FVector(
			static_cast<double>(-14.0f * Lean),
			static_cast<double>(Side * 34.0f * Lean),
			static_cast<double>(-Drop * Down + Breath * 0.5f));
		OutTurn = FRotator(
			static_cast<double>(-9.0f * Knees * (1.0f - Lean) + 7.0f * Lean + Breath * 0.35f + FMath::Sin(Local * 47.0f) * Shake),
			static_cast<double>(Side * 11.0f * Lean + FMath::Sin(Local * 39.0f + 1.0f) * Shake),
			static_cast<double>(Side * 72.0f * Lean + Breath * 0.6f));
	}
}
