#if WITH_DEV_AUTOMATION_TESTS

#include "Gameplay/Animation/AHFallSolver.h"
#include "Misc/AutomationTest.h"

namespace AHFallSolverTestSupport
{
	/** A plain standing figure: trunk, head, two arms, two legs. */
	void MakeFigure(TArray<int32>& OutParents, TArray<FAHJointPose>& OutPose)
	{
		const auto Add = [&OutParents, &OutPose](int32 Parent, double X, double Y, double Z)
		{
			OutParents.Add(Parent);
			FAHJointPose Joint;
			Joint.Position = FVector(X, Y, Z);
			OutPose.Add(Joint);
			return OutPose.Num() - 1;
		};
		const int32 Pelvis = Add(-1, 0.0, 0.0, 95.0);
		const int32 Spine = Add(Pelvis, 0.0, 0.0, 120.0);
		const int32 Chest = Add(Spine, 0.0, 0.0, 145.0);
		Add(Chest, 4.0, 0.0, 175.0);
		for (const double Side : {-1.0, 1.0})
		{
			const int32 Shoulder = Add(Chest, 0.0, Side * 20.0, 148.0);
			const int32 Elbow = Add(Shoulder, -4.0, Side * 26.0, 118.0);
			Add(Elbow, 12.0, Side * 26.0, 94.0);
			const int32 Hip = Add(Pelvis, 0.0, Side * 11.0, 92.0);
			const int32 Knee = Add(Hip, 5.0, Side * 12.0, 50.0);
			Add(Knee, 0.0, Side * 12.0, 8.0);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHFallSolverLaunchTest, "AshesOfHeaven.Animation.FallNeverLaunchesTheBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHFallSolverLaunchTest::RunTest(const FString& Parameters)
{
	TArray<int32> Parents;
	TArray<FAHJointPose> Standing;
	AHFallSolverTestSupport::MakeFigure(Parents, Standing);
	double Tallest = 0.0;
	for (const FAHJointPose& Joint : Standing)
	{
		Tallest = FMath::Max(Tallest, Joint.Position.Z);
	}

	// Dying against cover: a crate the body already stands in, from knee to chest height.
	for (const double CrateHeight : {0.0, 45.0, 79.0, 110.0})
	{
		FAHFallSolver Fall;
		if (!TestTrue(TEXT("A body falls even when nobody says which joint is its trunk"),
			Fall.Build(Parents, Standing, TConstArrayView<bool>())))
		{
			return false;
		}
		Fall.Surface.Heights.Init(0.0, FAHFallSurface::GridSize * FAHFallSurface::GridSize);
		for (int32 Y = 0; Y < FAHFallSurface::GridSize; ++Y)
		{
			for (int32 X = 0; X < FAHFallSurface::GridSize; ++X)
			{
				if (FAHFallSurface::GetSampleOffset(X, Y).X > -10.0)
				{
					Fall.Surface.Heights[Y * FAHFallSurface::GridSize + X] = CrateHeight;
				}
			}
		}
		Fall.AddVelocity(FVector(60.0, 0.0, 0.0));
		Fall.AddImpulse(2, FVector(330.0, 120.0, 40.0), 60.0);

		double Highest = 0.0;
		TArray<FAHJointPose> Pose;
		for (int32 Frame = 0; Frame < 360; ++Frame)
		{
			Fall.Advance(1.0 / 60.0);
			Fall.GetPose(Pose);
			for (const FAHJointPose& Joint : Pose)
			{
				Highest = FMath::Max(Highest, Joint.Position.Z);
			}
		}
		TestTrue(FString::Printf(TEXT("A %.0f cm crate does not throw the body (rose %.0f cm)"), CrateHeight, Highest - Tallest),
			Highest < Tallest + 25.0);
		TestTrue(FString::Printf(TEXT("The body lies still next to a %.0f cm crate"), CrateHeight), Fall.IsAtRest());
	}

	// Shot while its clip has it hopping or rearing up, at a slow and a fast frame rate.
	for (const double Hop : {10.0, 45.0, 90.0})
	{
		for (const double Seconds : {1.0 / 10.0, 1.0 / 60.0})
		{
			TArray<FAHJointPose> Before = Standing;
			for (FAHJointPose& Joint : Before)
			{
				Joint.Position.Z -= Hop;
			}
			FAHFallSolver Fall;
			Fall.Build(Parents, Standing, TConstArrayView<bool>());
			Fall.InheritMotion(Before, Seconds);
			Fall.AddImpulse(2, FVector(330.0, 120.0, 40.0), 60.0);
			double Highest = 0.0;
			TArray<FAHJointPose> Pose;
			for (int32 Frame = 0; Frame < 120; ++Frame)
			{
				Fall.Advance(1.0 / 60.0);
				Fall.GetPose(Pose);
				for (const FAHJointPose& Joint : Pose)
				{
					Highest = FMath::Max(Highest, Joint.Position.Z);
				}
			}
			TestTrue(FString::Printf(TEXT("A body shot during a %.0f cm hop at %.0f frames a second drops (rose %.0f cm)"),
				Hop, 1.0 / Seconds, Highest - Tallest), Highest < Tallest + 25.0);
		}
	}
	return true;
}

#endif
