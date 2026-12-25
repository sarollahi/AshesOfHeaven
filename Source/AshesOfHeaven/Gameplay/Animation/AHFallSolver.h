#pragma once

#include "CoreMinimal.h"

/** One joint of a body. Positions are centimetres in a Z-up space centred on the body. */
struct FAHJointPose
{
	FVector Position = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
};

/** The ground and walls around a body, sampled once when it dies. */
struct ASHESOFHEAVEN_API FAHFallSurface
{
	struct FWall
	{
		FVector Point = FVector::ZeroVector;
		FVector Normal = FVector::XAxisVector;
	};

	/** Samples along one side of the height grid. */
	static constexpr int32 GridSize = 15;
	/** Distance between samples in centimetres. */
	static constexpr double Spacing = 32.0;

	FVector2D Centre = FVector2D::ZeroVector;
	/** GridSize squared heights, X fastest. Empty means flat ground at FlatHeight. */
	TArray<double> Heights;
	double FlatHeight = 0.0;
	TArray<FWall> Walls;

	static FVector2D GetSampleOffset(int32 X, int32 Y)
	{
		return FVector2D((X - (GridSize - 1) * 0.5) * Spacing, (Y - (GridSize - 1) * 0.5) * Spacing);
	}
	double GetHeight(const FVector& Position, FVector& OutNormal) const;
};

/**
 * Drops a body to the ground from whatever pose it died in.
 *
 * The creatures' generated collision bodies overlap, so handing them to the physics engine throws
 * the parts apart, and a single recorded death ignores the shot, the slope and the speed the body
 * was moving at. This treats each joint as a weight on a stiff link instead: limbs go loose, the
 * trunk holds its shape, and everything comes to rest on the ground that is really there.
 *
 * Knows nothing about bone names or assets, so every skeleton uses the same code.
 */
class ASHESOFHEAVEN_API FAHFallSolver
{
public:
	/**
	 * @param Parents parent index per joint, parents before children, -1 for the first.
	 * @param Skinned whether the joint moves any of the visible mesh. Empty means all do.
	 */
	bool Build(TConstArrayView<int32> Parents, TConstArrayView<FAHJointPose> Pose,
		TConstArrayView<bool> Skinned, int32 KnownTrunk = INDEX_NONE);
	/** The joint a body hangs from, given which joints have a solid shape. Rigs often put animation
	 *  handles above it, and those must not be mistaken for part of the body. */
	static int32 FindTrunk(TConstArrayView<int32> Parents, TConstArrayView<bool> Skinned, TConstArrayView<bool> Solid);
	void Reset();

	/** Carries the motion of the last animated frame into the fall. */
	void InheritMotion(TConstArrayView<FAHJointPose> PreviousPose, double Seconds);
	void AddVelocity(const FVector& Velocity);
	/** Pushes the struck joint hardest and its neighbours less, in centimetres per second. */
	void AddImpulse(int32 Joint, const FVector& Velocity, double Reach);

	/** Turns the whole body about its middle, so it can be spun round or flipped by a blast. */
	void AddSpin(const FVector& RadiansPerSecond);

	void Advance(double Seconds);
	void GetPose(TArray<FAHJointPose>& OutPose) const { OutPose = Result; }

	bool IsBuilt() const { return !Nodes.IsEmpty(); }
	bool IsAtRest() const { return bAtRest; }
	double GetElapsed() const { return Elapsed; }
	/** The nearest joint to a point that this simulation actually moves. */
	int32 FindNearestJoint(const FVector& Position) const;
	double GetJointRadius(int32 Joint) const;

	FAHFallSurface Surface;

private:
	struct FNode
	{
		int32 Joint = INDEX_NONE;
		int32 Parent = INDEX_NONE;
		FVector Position = FVector::ZeroVector;
		FVector Previous = FVector::ZeroVector;
		double Radius = 1.0;
		double InverseMass = 1.0;
		/** 1 for the trunk, 0 for a fingertip. */
		double Core = 0.0;
		TArray<int32> Children;
	};
	struct FLink
	{
		int32 A = 0;
		int32 B = 0;
		double Minimum = 0.0;
		double Maximum = 0.0;
		double Stiffness = 1.0;
	};
	/** A joint, the one before it and the one after it. */
	struct FBend
	{
		int32 Before = 0;
		int32 Middle = 0;
		int32 After = 0;
	};

	/** Lowers the ground wherever the body already stands in something solid. Bodies die against cover
	 *  all the time, and being pushed out of a crate would launch them. */
	void MakeRoom();
	double MeasureEnergy(double Seconds) const;
	void Substep(double Seconds);
	void SolveLink(const FLink& Link);
	void HoldPose(double Strength);
	void Collide();
	void UpdateRotations();
	FQuat FitRotation(int32 NodeIndex, const FQuat& Guess) const;

	TArray<int32> JointParents;
	TArray<FAHJointPose> Start;
	TArray<FAHJointPose> Result;
	TArray<int32> JointToNode;
	TArray<bool> OnTrunk;
	/** For joints outside the trunk's own tree, the joint they ride along with. */
	TArray<int32> Carriers;
	int32 Trunk = INDEX_NONE;
	TArray<FNode> Nodes;
	TArray<FLink> Links;
	TArray<FLink> Contacts;
	TArray<FBend> Bends;
	double Elapsed = 0.0;
	double Remainder = 0.0;
	double StillSeconds = 0.0;
	/** The most motion plus height the body may still have. Only ever goes down as it falls. */
	double Energy = TNumericLimits<double>::Max();
	bool bAtRest = false;
};

/** Adds the reactions of a living body on top of whatever clip it is playing. */
class ASHESOFHEAVEN_API FAHBodyReaction
{
public:
	void Reset();
	/** Bends the struck joint and the ones that carry it away from the shot. */
	void AddHit(TConstArrayView<int32> Chain, const FVector& Axis, double PeakRadians);
	void Advance(double Seconds);
	/** Rotation vector to add to a joint, in the same space the axis was given in. */
	FVector GetRotation(int32 Joint) const;
	bool IsActive() const { return !Springs.IsEmpty(); }

private:
	struct FSpring
	{
		int32 Joint = INDEX_NONE;
		FVector Offset = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
	};
	TArray<FSpring> Springs;
};
