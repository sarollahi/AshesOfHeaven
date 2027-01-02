#include "Gameplay/Story/AHStoryShots.h"

#include "AshesOfHeaven.h"
#include "Gameplay/Characters/AHSoldierArmor.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

namespace
{
	// One thing a line. "to" is where something moves over the length of the scene.
	//   shot    name
	//   camera  at to look lookto lens lensto stop focus bias hand follow ride roll rollto ease
	//   grade   exposure sky lamps fog bloom
	//   light   at to color cd radius size from rise until fall flicker shadow, as a beam: cone inner look lookto air on
	//   person  who at yaw anim phase speed rifle glow start tempo once lift + face
	//   guard   at yaw anim phase speed rifle start tempo once lift
	//   creature name at yaw anim(Idle Walk Run Attack Death, and what only it can do) phase speed glow start tempo once lift pitch roll scale
	//   vehicle at yaw speed start
	//   prop    mesh at yaw scale
	//   mood    of at over glow + face
	//   effect  name at scale start warm
	//   jolt    at strength
	// face: blink wide down worry jaw smile frown press round side up
	const TCHAR* const StoryShotScript =
#include "Gameplay/Story/AHStoryShotScript.inl"
	;

	/** One line of a scene: its first word, and what it says about what. */
	class FShotLine
	{
	public:
		explicit FShotLine(const FString& Text)
		{
			TArray<FString> Words;
			Text.ParseIntoArrayWS(Words);
			for (int32 Index = 0; Index < Words.Num(); ++Index)
			{
				FString Key;
				FString Value;
				if (Index == 0)
				{
					Kind = Words[0];
				}
				else if (Words[Index].Split(TEXT("="), &Key, &Value))
				{
					Values.Add(Key, Value);
				}
				else
				{
					Name = Words[Index];
				}
			}
		}

		bool Take(const TCHAR* Key, FString& Out)
		{
			return Values.RemoveAndCopyValue(FString(Key), Out);
		}

		void Take(const TCHAR* Key, float& Out)
		{
			FString Value;
			if (Take(Key, Value) && !LexTryParseString(Out, *Value))
			{
				Problems.Add(FString::Printf(TEXT("%s=%s is no number"), Key, *Value));
			}
		}

		void Take(const TCHAR* Key, bool& Out)
		{
			float Value = Out ? 1.0f : 0.0f;
			Take(Key, Value);
			Out = Value > 0.5f;
		}

		/** True when the line has it. */
		bool Take(const TCHAR* Key, FVector& Out)
		{
			FString Value;
			if (!Take(Key, Value))
			{
				return false;
			}
			TArray<FString> Parts;
			Value.ParseIntoArray(Parts, TEXT(","));
			double Place[3] = {0.0, 0.0, 0.0};
			bool bGood = Parts.Num() == 3;
			for (int32 Index = 0; bGood && Index < 3; ++Index)
			{
				bGood = LexTryParseString(Place[Index], *Parts[Index]);
			}
			if (!bGood)
			{
				Problems.Add(FString::Printf(TEXT("%s=%s is no place"), Key, *Value));
				return false;
			}
			Out = FVector(Place[0], Place[1], Place[2]);
			return true;
		}

		void Take(FAHFace& Out)
		{
			Take(TEXT("blink"), Out.Blink);
			Take(TEXT("wide"), Out.Wide);
			Take(TEXT("down"), Out.BrowsDown);
			Take(TEXT("worry"), Out.BrowsWorry);
			Take(TEXT("jaw"), Out.JawOpen);
			Take(TEXT("smile"), Out.Smile);
			Take(TEXT("frown"), Out.Frown);
			Take(TEXT("press"), Out.Press);
			Take(TEXT("round"), Out.Round);
			Take(TEXT("side"), Out.LookSide);
			Take(TEXT("up"), Out.LookUp);
		}

		void Finish()
		{
			for (const TPair<FString, FString>& Left : Values)
			{
				Problems.Add(FString::Printf(TEXT("%s knows no %s"), *Kind, *Left.Key));
			}
		}

		FString Kind;
		/** The word without a value. */
		FString Name;
		TArray<FString> Problems;

	private:
		TMap<FString, FString> Values;
	};

	bool FindShotPerson(const FString& Name, EAHStoryPerson& OutPerson)
	{
		for (int32 Index = 0; Index <= static_cast<int32>(EAHStoryPerson::WalkerWoman); ++Index)
		{
			const EAHStoryPerson Person = static_cast<EAHStoryPerson>(Index);
			if (Name.Equals(AHStoryPeople::GetName(Person), ESearchCase::IgnoreCase))
			{
				OutPerson = Person;
				return true;
			}
		}
		return false;
	}

	FAHFace BlendShotFace(const FAHFace& A, const FAHFace& B, float Along)
	{
		FAHFace Face;
		Face.Blink = FMath::Lerp(A.Blink, B.Blink, Along);
		Face.Wide = FMath::Lerp(A.Wide, B.Wide, Along);
		Face.BrowsDown = FMath::Lerp(A.BrowsDown, B.BrowsDown, Along);
		Face.BrowsWorry = FMath::Lerp(A.BrowsWorry, B.BrowsWorry, Along);
		Face.JawOpen = FMath::Lerp(A.JawOpen, B.JawOpen, Along);
		Face.Smile = FMath::Lerp(A.Smile, B.Smile, Along);
		Face.Frown = FMath::Lerp(A.Frown, B.Frown, Along);
		Face.Press = FMath::Lerp(A.Press, B.Press, Along);
		Face.Round = FMath::Lerp(A.Round, B.Round, Along);
		Face.LookSide = FMath::Lerp(A.LookSide, B.LookSide, Along);
		Face.LookUp = FMath::Lerp(A.LookUp, B.LookUp, Along);
		return Face;
	}

	struct FShotAnimation
	{
		const TCHAR* Name;
		const TCHAR* Path;
	};

	const FShotAnimation ShotAnimations[] = {
		{TEXT("Idle"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")},
		{TEXT("Walk"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd")},
		{TEXT("Jog"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd")},
		{TEXT("RifleIdle"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS")},
		{TEXT("RifleWalk"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/Walk/MF_Rifle_Walk_Fwd.MF_Rifle_Walk_Fwd")},
		{TEXT("RifleJog"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Fwd.MF_Rifle_Jog_Fwd")},
		{TEXT("RifleWalkBack"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/Walk/MF_Rifle_Walk_Bwd.MF_Rifle_Walk_Bwd")},
		{TEXT("RifleFire"), TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Fire.MM_Rifle_Fire")},
		{TEXT("WalkBack"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Bwd.MF_Unarmed_Walk_Bwd")},
		{TEXT("FallBack"), TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01")},
		{TEXT("FallFront"), TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Back_01.MM_Death_Back_01")},
		{TEXT("Floating"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop")},
	};
}

void FAHShot::GetView(float Time, float Length, const FVector& Followed, FVector& OutLocation, FRotator& OutRotation, float& OutLens, float& OutFocus) const
{
	double Along = static_cast<double>(FMath::Clamp(Time / FMath::Max(0.1f, Length), 0.0f, 1.0f));
	if (Camera.bEase)
	{
		Along = FMath::SmoothStep(0.0, 1.0, Along);
	}
	const FVector Look = FMath::Lerp(Camera.LookFrom, Camera.LookTo, Along) + (Camera.Follow != INDEX_NONE ? Followed : FVector::ZeroVector);
	OutLocation = FMath::Lerp(Camera.From, Camera.To, Along) + (Camera.bRide ? Followed : FVector::ZeroVector);
	OutRotation = (Look - OutLocation).Rotation();
	OutRotation.Roll = FMath::Lerp(static_cast<double>(Camera.RollFrom), static_cast<double>(Camera.RollTo), Along);
	OutLens = FMath::Lerp(Camera.LensFrom, Camera.LensTo, static_cast<float>(Along));
	OutFocus = Camera.Focus > 0.0f ? Camera.Focus : static_cast<float>(FVector::Dist(Look, OutLocation));

	// The breath of whoever holds the camera. Through a long lens less of it is seen.
	const float Hand = Camera.Hand * FMath::Clamp(OutLens / 50.0f, 0.2f, 1.2f);
	OutRotation.Pitch += static_cast<double>((FMath::Sin(Time * 0.9f) * 0.22f + FMath::Sin(Time * 2.1f + 0.7f) * 0.07f) * Hand);
	OutRotation.Yaw += static_cast<double>((FMath::Sin(Time * 0.6f + 1.0f) * 0.26f + FMath::Sin(Time * 1.7f) * 0.08f) * Hand);
	for (const FAHShotJolt& Jolt : Jolts)
	{
		const float Since = Time - Jolt.At;
		if (Since > 0.0f)
		{
			const float Shake = Jolt.Strength * FMath::Exp(-Since * 2.6f) * FMath::Min(1.0f, Since * 20.0f);
			OutRotation.Pitch += static_cast<double>(FMath::Sin(Since * 41.0f) * Shake);
			OutRotation.Yaw += static_cast<double>(FMath::Sin(Since * 33.0f + 2.0f) * Shake * 0.7f);
			OutRotation.Roll += static_cast<double>(FMath::Sin(Since * 27.0f + 1.0f) * Shake * 0.6f);
		}
	}
}

void FAHShot::GetMood(int32 Actor, float Time, FAHFace& OutMood, float& OutGlow) const
{
	OutMood = Actors[Actor].Mood;
	OutGlow = Actors[Actor].Glow;
	for (const FAHShotMood& Mood : Moods)
	{
		if (Mood.Actor == Actor && Time > Mood.At)
		{
			const float Along = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((Time - Mood.At) / FMath::Max(0.01f, Mood.Over), 0.0f, 1.0f));
			OutMood = BlendShotFace(OutMood, Mood.Mood, Along);
			OutGlow = FMath::Lerp(OutGlow, Mood.Glow, Along);
		}
	}
}

float FAHShot::GetLevel(const FAHShotLight& Light, float Time, int32 Seed)
{
	const float On = FMath::Clamp((Time - Light.From) / FMath::Max(0.001f, Light.Rise), 0.0f, 1.0f);
	const float Off = 1.0f - FMath::Clamp((Time - Light.Until) / FMath::Max(0.001f, Light.Fall), 0.0f, 1.0f);
	const float Shift = static_cast<float>(Seed) * 1.7f;
	const float Fire = 0.5f + 0.22f * FMath::Sin(Time * 11.3f + Shift) + 0.17f * FMath::Sin(Time * 17.9f + Shift * 2.3f) + 0.11f * FMath::Sin(Time * 29.0f + Shift * 0.7f);
	return On * On * Off * (1.0f - Light.Flicker * (1.0f - Fire) * 0.75f);
}

TArray<FAHShot> AHStoryShots::Read(const FString& Text, TArray<FString>& OutProblems)
{
	TArray<FAHShot> Shots;
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	for (const FString& Whole : Lines)
	{
		const FString Trimmed = Whole.TrimStartAndEnd();
		// Remarks, and the two lines that make the script a piece of C++.
		if (Trimmed.IsEmpty() || Trimmed.StartsWith(TEXT("#")) || Trimmed.StartsWith(TEXT("TEXT(")) || Trimmed.StartsWith(TEXT(")")))
		{
			continue;
		}
		FShotLine Line(Trimmed);
		if (Line.Kind == TEXT("shot"))
		{
			Shots.AddDefaulted_GetRef().Name = Line.Name;
		}
		else if (Shots.IsEmpty())
		{
			Line.Problems.Add(TEXT("belongs to no shot"));
		}
		else if (Line.Kind == TEXT("camera"))
		{
			FAHShotCamera& Camera = Shots.Last().Camera;
			Line.Take(TEXT("at"), Camera.From);
			Camera.To = Camera.From;
			Line.Take(TEXT("to"), Camera.To);
			Line.Take(TEXT("look"), Camera.LookFrom);
			Camera.LookTo = Camera.LookFrom;
			Line.Take(TEXT("lookto"), Camera.LookTo);
			Line.Take(TEXT("lens"), Camera.LensFrom);
			Camera.LensTo = Camera.LensFrom;
			Line.Take(TEXT("lensto"), Camera.LensTo);
			Line.Take(TEXT("stop"), Camera.Stop);
			Line.Take(TEXT("focus"), Camera.Focus);
			Line.Take(TEXT("bias"), Camera.Bias);
			Line.Take(TEXT("hand"), Camera.Hand);
			float Follow = -1.0f;
			Line.Take(TEXT("follow"), Follow);
			Camera.Follow = FMath::RoundToInt(Follow);
			Line.Take(TEXT("ride"), Camera.bRide);
			Line.Take(TEXT("roll"), Camera.RollFrom);
			Camera.RollTo = Camera.RollFrom;
			Line.Take(TEXT("rollto"), Camera.RollTo);
			Line.Take(TEXT("ease"), Camera.bEase);
		}
		else if (Line.Kind == TEXT("grade"))
		{
			FAHShotGrade& Grade = Shots.Last().Grade;
			Grade.bSet = true;
			Line.Take(TEXT("exposure"), Grade.Exposure);
			Line.Take(TEXT("sky"), Grade.Sky);
			Line.Take(TEXT("lamps"), Grade.Lamps);
			Line.Take(TEXT("fog"), Grade.Fog);
			Line.Take(TEXT("bloom"), Grade.Bloom);
		}
		else if (Line.Kind == TEXT("light"))
		{
			FAHShotLight& Light = Shots.Last().Lights.AddDefaulted_GetRef();
			Line.Take(TEXT("at"), Light.At);
			Light.To = Light.At;
			Line.Take(TEXT("to"), Light.To);
			FString Color;
			if (Line.Take(TEXT("color"), Color))
			{
				Light.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Color));
			}
			Line.Take(TEXT("cd"), Light.Candela);
			Line.Take(TEXT("radius"), Light.Radius);
			Line.Take(TEXT("size"), Light.Source);
			Line.Take(TEXT("from"), Light.From);
			Line.Take(TEXT("rise"), Light.Rise);
			Line.Take(TEXT("until"), Light.Until);
			Line.Take(TEXT("fall"), Light.Fall);
			Line.Take(TEXT("flicker"), Light.Flicker);
			Line.Take(TEXT("shadow"), Light.bShadow);
			Line.Take(TEXT("cone"), Light.Cone);
			Line.Take(TEXT("inner"), Light.Inner);
			Line.Take(TEXT("look"), Light.Look);
			Light.LookTo = Light.Look;
			Line.Take(TEXT("lookto"), Light.LookTo);
			Line.Take(TEXT("air"), Light.Air);
			float On = -1.0f;
			Line.Take(TEXT("on"), On);
			Light.On = FMath::RoundToInt(On);
		}
		else if (Line.Kind == TEXT("person") || Line.Kind == TEXT("guard") || Line.Kind == TEXT("vehicle") || Line.Kind == TEXT("prop") || Line.Kind == TEXT("creature"))
		{
			FAHShotActor& Actor = Shots.Last().Actors.AddDefaulted_GetRef();
			Actor.Role = Line.Kind == TEXT("person") ? EAHShotRole::Person : Line.Kind == TEXT("guard") ? EAHShotRole::Guard
				: Line.Kind == TEXT("prop") ? EAHShotRole::Prop : Line.Kind == TEXT("creature") ? EAHShotRole::Creature : EAHShotRole::Vehicle;
			Actor.Mesh = Line.Name;
			if (Actor.Role == EAHShotRole::Person && !FindShotPerson(Line.Name, Actor.Person))
			{
				Line.Problems.Add(FString::Printf(TEXT("nobody is called %s"), *Line.Name));
			}
			Line.Take(TEXT("at"), Actor.At);
			Line.Take(TEXT("yaw"), Actor.Yaw);
			Line.Take(TEXT("scale"), Actor.Scale);
			if (Actor.Role != EAHShotRole::Prop)
			{
				Line.Take(TEXT("speed"), Actor.Speed);
				Line.Take(TEXT("start"), Actor.Start);
			}
			if (Actor.Role == EAHShotRole::Person || Actor.Role == EAHShotRole::Guard || Actor.Role == EAHShotRole::Creature)
			{
				Line.Take(TEXT("tempo"), Actor.Tempo);
				Line.Take(TEXT("lift"), Actor.Lift);
				Line.Take(TEXT("once"), Actor.bOnce);
			}
			if (Actor.Role == EAHShotRole::Creature)
			{
				// Without a word about it a creature shines as it does in a fight.
				Actor.Glow = -1.0f;
				Line.Take(TEXT("anim"), Actor.Animation);
				Line.Take(TEXT("phase"), Actor.Phase);
				Line.Take(TEXT("glow"), Actor.Glow);
				Line.Take(TEXT("pitch"), Actor.Pitch);
				Line.Take(TEXT("roll"), Actor.Roll);
			}
			if (Actor.Role == EAHShotRole::Person || Actor.Role == EAHShotRole::Guard)
			{
				Line.Take(TEXT("anim"), Actor.Animation);
				Line.Take(TEXT("phase"), Actor.Phase);
				Line.Take(TEXT("rifle"), Actor.bRifle);
				Line.Take(TEXT("glow"), Actor.Glow);
				Line.Take(Actor.Mood);
				if (GetAnimation(Actor.Animation).IsEmpty())
				{
					Line.Problems.Add(FString::Printf(TEXT("no animation is called %s"), *Actor.Animation));
				}
			}
		}
		else if (Line.Kind == TEXT("mood"))
		{
			FAHShotMood& Mood = Shots.Last().Moods.AddDefaulted_GetRef();
			float Of = 0.0f;
			Line.Take(TEXT("of"), Of);
			Mood.Actor = FMath::RoundToInt(Of);
			Line.Take(TEXT("at"), Mood.At);
			Line.Take(TEXT("over"), Mood.Over);
			Line.Take(TEXT("glow"), Mood.Glow);
			Line.Take(Mood.Mood);
			if (!Shots.Last().Actors.IsValidIndex(Mood.Actor))
			{
				Line.Problems.Add(FString::Printf(TEXT("there is no actor %d yet"), Mood.Actor));
			}
		}
		else if (Line.Kind == TEXT("effect"))
		{
			FAHShotEffect& Effect = Shots.Last().Effects.AddDefaulted_GetRef();
			Effect.Name = Line.Name;
			Line.Take(TEXT("at"), Effect.At);
			Line.Take(TEXT("scale"), Effect.Scale);
			Line.Take(TEXT("start"), Effect.Start);
			Line.Take(TEXT("warm"), Effect.Warm);
		}
		else if (Line.Kind == TEXT("jolt"))
		{
			FAHShotJolt& Jolt = Shots.Last().Jolts.AddDefaulted_GetRef();
			Line.Take(TEXT("at"), Jolt.At);
			Line.Take(TEXT("strength"), Jolt.Strength);
		}
		else
		{
			Line.Problems.Add(TEXT("is nothing a scene has"));
		}
		Line.Finish();
		for (const FString& Problem : Line.Problems)
		{
			OutProblems.Add(FString::Printf(TEXT("%s: %s"), *Trimmed.Left(60), *Problem));
		}
	}
	for (FAHShot& Shot : Shots)
	{
		if (Shot.Camera.Follow != INDEX_NONE && !Shot.Actors.IsValidIndex(Shot.Camera.Follow))
		{
			OutProblems.Add(FString::Printf(TEXT("shot %s: the camera follows nobody"), *Shot.Name));
			Shot.Camera.Follow = INDEX_NONE;
		}
		for (FAHShotLight& Light : Shot.Lights)
		{
			if (Light.On != INDEX_NONE && !Shot.Actors.IsValidIndex(Light.On))
			{
				OutProblems.Add(FString::Printf(TEXT("shot %s: nobody carries a light"), *Shot.Name));
				Light.On = INDEX_NONE;
			}
		}
		Shot.Moods.RemoveAll([&Shot](const FAHShotMood& Mood) { return !Shot.Actors.IsValidIndex(Mood.Actor); });
	}
	return Shots;
}

const TArray<FAHShot>& AHStoryShots::GetAll()
{
	static const TArray<FAHShot> Shots = []()
	{
		FString Text(StoryShotScript);
#if !UE_BUILD_SHIPPING
		FString File;
		FString Tried;
		if (FParse::Value(FCommandLine::Get(), TEXT("StageFile="), File) && FFileHelper::LoadFileToString(Tried, *File))
		{
			UE_LOG(LogAshesOfHeaven, Display, TEXT("[Stage] scenes come from %s"), *File);
			Text = MoveTemp(Tried);
		}
#endif
		TArray<FString> Problems;
		TArray<FAHShot> Result = Read(Text, Problems);
		for (const FString& Problem : Problems)
		{
			UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Stage] %s"), *Problem);
		}
		return Result;
	}();
	return Shots;
}

const FAHShot* AHStoryShots::Find(const FString& Name)
{
	return GetAll().FindByPredicate([&Name](const FAHShot& Shot) { return Shot.Name == Name; });
}

FString AHStoryShots::GetAnimation(const FString& Name)
{
	for (const FShotAnimation& Animation : ShotAnimations)
	{
		if (Name == Animation.Name)
		{
			return Animation.Path;
		}
	}
	return FString();
}

TArray<FSoftObjectPath> AHStoryShots::GetAssetPaths()
{
	TArray<FSoftObjectPath> Paths = AHStoryPeople::GetAssetPaths();
	Paths.Append(AHSoldierArmor::GetAssetPaths());
	for (const FShotAnimation& Animation : ShotAnimations)
	{
		Paths.Add(FSoftObjectPath(Animation.Path));
	}
	return Paths;
}
