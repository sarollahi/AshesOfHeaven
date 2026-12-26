#include "Gameplay/Animation/AHFallSolver.h"

namespace AHFall
{
	constexpr double StepSeconds = 1.0 / 120.0;
	constexpr int32 Iterations = 10;
	constexpr double Gravity = 980.0;
	/** Everything is asleep by now even if a limb is still sliding a millimetre a second. */
	constexpr double LongestFallSeconds = 3.2;
	constexpr double SpringRate = 15.0;
	constexpr double SpringDamping = 0.52;
	constexpr double LargestBend = 0.55;

	double Smooth(double From, double To, double Value)
	{
		const double T = FMath::Clamp((Value - From) / FMath::Max(1.0e-6, To - From), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	FQuat FromRotationVector(const FVector& Vector)
	{
		const double Angle = Vector.Size();
		return Angle < 1.0e-9 ? FQuat::Identity : FQuat(Vector / Angle, Angle);
	}
}

double FAHFallSurface::GetHeight(const FVector& Position, FVector& OutNormal) const
{
	OutNormal = FVector::UpVector;
	if (Heights.Num() != GridSize * GridSize)
	{
		return FlatHeight;
	}
	const double GridX = FMath::Clamp((Position.X - Centre.X) / Spacing + (GridSize - 1) * 0.5, 0.0, GridSize - 1.001);
	const double GridY = FMath::Clamp((Position.Y - Centre.Y) / Spacing + (GridSize - 1) * 0.5, 0.0, GridSize - 1.001);
	const int32 X = static_cast<int32>(GridX);
	const int32 Y = static_cast<int32>(GridY);
	const double AlongX = GridX - X;
	const double AlongY = GridY - Y;
	const double H00 = Heights[Y * GridSize + X];
	const double H10 = Heights[Y * GridSize + X + 1];
	const double H01 = Heights[(Y + 1) * GridSize + X];
	const double H11 = Heights[(Y + 1) * GridSize + X + 1];
	const double SlopeX = FMath::Lerp(H10 - H00, H11 - H01, AlongY) / Spacing;
	const double SlopeY = FMath::Lerp(H01 - H00, H11 - H10, AlongX) / Spacing;
	OutNormal = FVector(-SlopeX, -SlopeY, 1.0).GetSafeNormal();
	return FMath::Lerp(FMath::Lerp(H00, H10, AlongX), FMath::Lerp(H01, H11, AlongX), AlongY);
}

void FAHFallSolver::Reset()
{
	JointParents.Reset();
	Start.Reset();
	Result.Reset();
	JointToNode.Reset();
	OnTrunk.Reset();
	Carriers.Reset();
	Trunk = INDEX_NONE;
	Nodes.Reset();
	Links.Reset();
	Contacts.Reset();
	Bends.Reset();
	Elapsed = 0.0;
	Remainder = 0.0;
	StillSeconds = 0.0;
	Energy = TNumericLimits<double>::Max();
	bAtRest = false;
}

int32 FAHFallSolver::FindTrunk(
	TConstArrayView<int32> Parents, TConstArrayView<bool> Skinned, TConstArrayView<bool> Solid)
{
	const int32 Count = Parents.Num();
	if (Skinned.Num() != Count || Solid.Num() != Count)
	{
		return INDEX_NONE;
	}
	// The joint every solid part hangs from, found by letting each part report to its parent.
	TArray<int32> SolidBelow;
	SolidBelow.Init(0, Count);
	int32 Total = 0;
	for (int32 Joint = Count - 1; Joint >= 0; --Joint)
	{
		SolidBelow[Joint] += Solid[Joint] ? 1 : 0;
		Total += Solid[Joint] ? 1 : 0;
		if (Parents[Joint] >= 0)
		{
			SolidBelow[Parents[Joint]] += SolidBelow[Joint];
		}
	}
	int32 Found = INDEX_NONE;
	for (int32 Joint = 0; Total > 0 && Joint < Count; ++Joint)
	{
		Found = SolidBelow[Joint] == Total ? Joint : Found;
	}
	// A pelvis with a tail but no solid shape of its own still belongs to the body.
	while (Found > 0 && Parents[Found] >= 0 && Skinned[Parents[Found]])
	{
		Found = Parents[Found];
	}
	return Found;
}

bool FAHFallSolver::Build(TConstArrayView<int32> Parents, TConstArrayView<FAHJointPose> Pose,
	TConstArrayView<bool> Skinned, int32 KnownTrunk)
{
	Reset();
	const int32 Count = Parents.Num();
	if (Count < 3 || Pose.Num() != Count || (!Skinned.IsEmpty() && Skinned.Num() != Count))
	{
		return false;
	}
	JointParents.Append(Parents.GetData(), Count);
	Start.Append(Pose.GetData(), Count);
	Result = Start;
	JointToNode.Init(INDEX_NONE, Count);

	// Rigs carry handles and floor markers that move nothing. Weighing them down with the body
	// would prop it up on an invisible stick, so only joints that shape the mesh take part, plus
	// the bare tip that ends a finger or a tail.
	TArray<int32> ChildCount;
	ChildCount.Init(0, Count);
	for (int32 Joint = 1; Joint < Count; ++Joint)
	{
		if (Parents[Joint] < 0 || Parents[Joint] >= Joint)
		{
			Reset();
			return false;
		}
		++ChildCount[Parents[Joint]];
	}
	TArray<bool> Used;
	Used.Init(true, Count);
	if (!Skinned.IsEmpty())
	{
		for (int32 Joint = 0; Joint < Count; ++Joint)
		{
			const int32 Parent = Parents[Joint];
			const bool bTip = Parent >= 0 && ChildCount[Joint] == 0 && ChildCount[Parent] == 1 && Skinned[Parent];
			Used[Joint] = Skinned[Joint] || bTip;
		}
	}

	// Total length hanging off each joint. A trunk carries every limb and a fingertip carries
	// nothing, which is a good stand-in for how thick and heavy that part of the body is.
	TArray<double> Carried;
	Carried.Init(0.0, Count);
	FBox Bounds(ForceInit);
	for (int32 Joint = Count - 1; Joint >= 0; --Joint)
	{
		if (Used[Joint])
		{
			Bounds += Pose[Joint].Position;
		}
		if (Joint > 0)
		{
			const int32 Parent = Parents[Joint];
			const double Length = Used[Joint] && Used[Parent]
				? FVector::Dist(Pose[Joint].Position, Pose[Parent].Position) : 0.0;
			Carried[Parent] += Carried[Joint] + Length;
		}
	}
	if (!Bounds.IsValid)
	{
		Reset();
		return false;
	}
	const double Extent = FMath::Max(10.0, Bounds.GetSize().GetMax());

	// Horns, teeth and small spikes ride along with whatever they grow from.
	for (int32 Joint = 1; Joint < Count; ++Joint)
	{
		const double Length = FVector::Dist(Pose[Joint].Position, Pose[Parents[Joint]].Position);
		if (Carried[Joint] + Length < Extent * 0.045)
		{
			Used[Joint] = false;
		}
	}
	for (int32 Joint = 0; Joint < Count; ++Joint)
	{
		// Two limbs meeting at an unskinned joint still need it to hold them together.
		if (!Used[Joint])
		{
			int32 UsedBranches = 0;
			for (int32 Child = Joint + 1; Child < Count; ++Child)
			{
				UsedBranches += Parents[Child] == Joint && Used[Child] && Carried[Child] > Extent * 0.15 ? 1 : 0;
			}
			Used[Joint] = UsedBranches >= 2;
		}
	}

	auto FindUsedAncestor = [&Parents, &Used](int32 Joint)
	{
		int32 Ancestor = Parents[Joint];
		while (Ancestor >= 0 && !Used[Ancestor])
		{
			Ancestor = Parents[Ancestor];
		}
		return Ancestor;
	};
	// A body has one trunk. Without better knowledge it is the chain that carries the most.
	if (KnownTrunk >= 0 && KnownTrunk < Count)
	{
		Trunk = KnownTrunk;
		Used[Trunk] = true;
	}
	const bool bSearch = Trunk == INDEX_NONE;
	for (int32 Joint = 0; bSearch && Joint < Count; ++Joint)
	{
		if (Used[Joint] && FindUsedAncestor(Joint) < 0 && (Trunk == INDEX_NONE || Carried[Joint] > Carried[Trunk]))
		{
			Trunk = Joint;
		}
	}
	if (Trunk == INDEX_NONE)
	{
		Reset();
		return false;
	}
	OnTrunk.Init(false, Count);
	for (int32 Joint = Trunk; Joint < Count; ++Joint)
	{
		OnTrunk[Joint] = Joint == Trunk || (Parents[Joint] >= 0 && OnTrunk[Parents[Joint]]);
	}
	// Some rigs hang the feet from an animation handle instead of the leg. Left alone they would
	// stay behind when the body falls, so each loose part rides on the nearest piece of body.
	Carriers.Init(INDEX_NONE, Count);
	for (int32 Joint = 0; Joint < Count; ++Joint)
	{
		if (OnTrunk[Joint])
		{
			continue;
		}
		const int32 Parent = Parents[Joint];
		if (Parent >= 0 && ChildCount[Parent] == 1)
		{
			Carriers[Joint] = Parent;
			continue;
		}
		double Nearest = TNumericLimits<double>::Max();
		for (int32 Other = Trunk; Other < Count; ++Other)
		{
			const double Distance = FVector::DistSquared(Pose[Joint].Position, Pose[Other].Position);
			if (OnTrunk[Other] && Used[Other] && Distance < Nearest)
			{
				Nearest = Distance;
				Carriers[Joint] = Other;
			}
		}
	}
	for (int32 Joint = Trunk; Joint < Count; ++Joint)
	{
		if (!Used[Joint] || !OnTrunk[Joint])
		{
			continue;
		}
		const int32 Ancestor = Joint == Trunk ? INDEX_NONE : FindUsedAncestor(Joint);
		FNode Node;
		Node.Joint = Joint;
		Node.Parent = Ancestor >= 0 ? JointToNode[Ancestor] : INDEX_NONE;
		Node.Position = Pose[Joint].Position;
		Node.Previous = Node.Position;
		const int32 Index = Nodes.Add(Node);
		JointToNode[Joint] = Index;
		if (Node.Parent != INDEX_NONE)
		{
			Nodes[Node.Parent].Children.Add(Index);
		}
	}
	if (Nodes.Num() < 3)
	{
		Reset();
		return false;
	}

	double Thickest = 0.0;
	for (FNode& Node : Nodes)
	{
		Node.Radius = FMath::Clamp(0.85 * FMath::Sqrt(FMath::Max(0.0, Carried[Node.Joint])), Extent * 0.008, Extent * 0.075);
		Thickest = FMath::Max(Thickest, Node.Radius);
	}
	for (FNode& Node : Nodes)
	{
		Node.Core = AHFall::Smooth(0.60, 0.98, Node.Radius / Thickest);
		const double Relative = FMath::Max(0.22, Node.Radius / Thickest);
		Node.InverseMass = 1.0 / (Relative * Relative);
	}

	auto AddLink = [this](int32 A, int32 B, double Slack, double Stiffness)
	{
		const double Distance = FVector::Dist(Nodes[A].Position, Nodes[B].Position);
		if (Distance > 0.01)
		{
			FLink Link;
			Link.A = A;
			Link.B = B;
			Link.Minimum = Distance * (1.0 - Slack);
			Link.Maximum = Distance * (1.0 + Slack * 0.35);
			Link.Stiffness = Stiffness;
			Links.Add(Link);
		}
	};
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		const FNode& Node = Nodes[Index];
		if (Node.Parent != INDEX_NONE)
		{
			AddLink(Node.Parent, Index, 0.0, 1.0);
			const int32 Before = Nodes[Node.Parent].Parent;
			if (Before != INDEX_NONE)
			{
				// The trunk bends a little, a knee or elbow folds a long way.
				const double Loose = 1.0 - Nodes[Node.Parent].Core;
				AddLink(Before, Index, 0.04 + 0.56 * Loose, 1.0);
				Bends.Add(FBend{Before, Node.Parent, Index});
			}
		}
		// Hips and shoulders keep their width.
		const int32 Siblings = Node.Children.Num();
		for (int32 First = 0; First < Siblings; ++First)
		{
			for (const int32 Offset : {1, FMath::Max(2, Siblings / 2)})
			{
				const int32 Second = (First + Offset) % Siblings;
				if (Second > First || (Offset > 1 && Second != First && Siblings > 3))
				{
					AddLink(Node.Children[First], Node.Children[Second], 0.02, 1.0);
				}
			}
		}
	}

	// The big parts of the body do not pass through each other.
	TArray<int32> Large;
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		if (Nodes[Index].Radius > Thickest * 0.3)
		{
			Large.Add(Index);
		}
	}
	Large.Sort([this](int32 A, int32 B) { return Nodes[A].Radius > Nodes[B].Radius; });
	Large.SetNum(FMath::Min(Large.Num(), 26));
	for (int32 First = 0; First < Large.Num(); ++First)
	{
		for (int32 Second = First + 1; Second < Large.Num(); ++Second)
		{
			const int32 A = Large[First];
			const int32 B = Large[Second];
			const int32 ParentA = Nodes[A].Parent;
			const int32 ParentB = Nodes[B].Parent;
			const bool bNeighbours = ParentA == B || ParentB == A || (ParentA != INDEX_NONE && ParentA == ParentB)
				|| (ParentA != INDEX_NONE && Nodes[ParentA].Parent == B) || (ParentB != INDEX_NONE && Nodes[ParentB].Parent == A);
			if (!bNeighbours)
			{
				FLink Contact;
				Contact.A = A;
				Contact.B = B;
				// Parts that already touch while standing are joined by flesh: a spine has to be able
				// to bend, so those may close up further. Only real gaps are kept open.
				const double Gap = FVector::Dist(Nodes[A].Position, Nodes[B].Position);
				Contact.Minimum = 0.85 * (Nodes[A].Radius + Nodes[B].Radius);
				if (Gap > Contact.Minimum * 1.15)
				{
					Contacts.Add(Contact);
				}
			}
		}
	}
	return true;
}

int32 FAHFallSolver::FindNearestJoint(const FVector& Position) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FNode& Node : Nodes)
	{
		const double Distance = FVector::DistSquared(Node.Position, Position);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Node.Joint;
		}
	}
	return Best;
}

double FAHFallSolver::GetJointRadius(int32 Joint) const
{
	const int32 Node = JointToNode.IsValidIndex(Joint) ? JointToNode[Joint] : INDEX_NONE;
	return Node == INDEX_NONE ? 0.0 : Nodes[Node].Radius;
}

void FAHFallSolver::InheritMotion(TConstArrayView<FAHJointPose> PreviousPose, double Seconds)
{
	if (PreviousPose.Num() != Start.Num() || Seconds < 1.0e-4)
	{
		return;
	}
	auto GetSpeed = [this, &PreviousPose, Seconds](const FNode& Node)
	{
		return (Start[Node.Joint].Position - PreviousPose[Node.Joint].Position) / Seconds;
	};
	FVector Whole = FVector::ZeroVector;
	double Mass = 0.0;
	for (const FNode& Node : Nodes)
	{
		Whole += GetSpeed(Node) / Node.InverseMass;
		Mass += 1.0 / Node.InverseMass;
	}
	Whole = Whole / FMath::Max(1.0e-9, Mass);
	// Limbs keep swinging, but the body as a whole only sinks. Its real travel is added separately, and
	// a clip that hops or rears up in its last frame would otherwise throw the corpse into the air.
	FVector Kept = FVector(Whole.X, Whole.Y, 0.0).GetClampedToMaxSize(90.0);
	Kept.Z = FMath::Clamp(Whole.Z, -200.0, 0.0);
	for (FNode& Node : Nodes)
	{
		Node.Previous -= (Kept + (GetSpeed(Node) - Whole).GetClampedToMaxSize(300.0)) * AHFall::StepSeconds;
	}
}

void FAHFallSolver::AddVelocity(const FVector& Velocity)
{
	for (FNode& Node : Nodes)
	{
		Node.Previous -= Velocity * AHFall::StepSeconds;
	}
	Energy = TNumericLimits<double>::Max();
	bAtRest = false;
}

void FAHFallSolver::AddImpulse(int32 Joint, const FVector& Velocity, double Reach)
{
	if (!Start.IsValidIndex(Joint))
	{
		return;
	}
	const FVector Centre = Result[Joint].Position;
	for (FNode& Node : Nodes)
	{
		const double Distance = FVector::Dist(Node.Position, Centre) / FMath::Max(1.0, Reach);
		Node.Previous -= Velocity * (FMath::Exp(-Distance * Distance) * AHFall::StepSeconds);
	}
	Energy = TNumericLimits<double>::Max();
	bAtRest = false;
}

void FAHFallSolver::AddSpin(const FVector& RadiansPerSecond)
{
	FVector Centre = FVector::ZeroVector;
	double Mass = 0.0;
	for (const FNode& Node : Nodes)
	{
		Centre += Node.Position / Node.InverseMass;
		Mass += 1.0 / Node.InverseMass;
	}
	if (Mass <= 0.0)
	{
		return;
	}
	Centre = Centre / Mass;
	for (FNode& Node : Nodes)
	{
		Node.Previous -= FVector::CrossProduct(RadiansPerSecond, Node.Position - Centre) * AHFall::StepSeconds;
	}
	Energy = TNumericLimits<double>::Max();
	bAtRest = false;
}

void FAHFallSolver::Advance(double Seconds)
{
	if (!IsBuilt() || bAtRest || Seconds <= 0.0)
	{
		return;
	}
	if (Elapsed <= 0.0)
	{
		MakeRoom();
	}
	// A long hitch drops the body a little late rather than through the floor.
	Remainder = FMath::Min(Remainder + Seconds, 0.25);
	bool bMoved = false;
	while (Remainder >= AHFall::StepSeconds && !bAtRest)
	{
		Remainder -= AHFall::StepSeconds;
		Substep(AHFall::StepSeconds);
		bMoved = true;
	}
	if (bMoved)
	{
		UpdateRotations();
	}
}

void FAHFallSolver::MakeRoom()
{
	if (Surface.Heights.Num() != FAHFallSurface::GridSize * FAHFallSurface::GridSize)
	{
		return;
	}
	for (const FNode& Node : Nodes)
	{
		// The grid is coarse, so everything the joint can touch comes down with it.
		const double Floor = Node.Position.Z - Node.Radius;
		for (int32 Y = 0; Y < FAHFallSurface::GridSize; ++Y)
		{
			for (int32 X = 0; X < FAHFallSurface::GridSize; ++X)
			{
				const FVector2D Offset = FAHFallSurface::GetSampleOffset(X, Y);
				double& Height = Surface.Heights[Y * FAHFallSurface::GridSize + X];
				if (Height > Floor && FMath::Abs(Surface.Centre.X + Offset.X - Node.Position.X) < FAHFallSurface::Spacing
					&& FMath::Abs(Surface.Centre.Y + Offset.Y - Node.Position.Y) < FAHFallSurface::Spacing)
				{
					Height = Floor;
				}
			}
		}
	}
}

double FAHFallSolver::MeasureEnergy(double Seconds) const
{
	double Total = 0.0;
	for (const FNode& Node : Nodes)
	{
		Total += ((Node.Position - Node.Previous).SizeSquared() / (Seconds * Seconds * 2.0)
			+ Node.Position.Z * AHFall::Gravity) / Node.InverseMass;
	}
	return Total;
}

void FAHFallSolver::Substep(double Seconds)
{
	Elapsed += Seconds;
	// Loose air drag at first, then more and more so the body settles instead of twitching.
	const double Drag = 0.6 + 9.0 * AHFall::Smooth(1.1, 2.6, Elapsed);
	const double Keep = FMath::Exp(-Drag * Seconds);
	for (FNode& Node : Nodes)
	{
		const FVector Move = (Node.Position - Node.Previous).GetClampedToMaxSize(1400.0 * Seconds) * Keep;
		Node.Previous = Node.Position;
		Node.Position += Move + FVector(0.0, 0.0, -AHFall::Gravity * Seconds * Seconds);
	}
	// What the shot and its own movement gave the body. Measured before the limits act, so being
	// eased out of a crate never counts as speed.
	Energy = FMath::Min(Energy, MeasureEnergy(Seconds));

	// Muscles give out over the first moments, so legs buckle instead of vanishing from under it.
	const double Muscle = 0.14 * (1.0 - AHFall::Smooth(0.0, 0.32, Elapsed));
	for (int32 Pass = 0; Pass < AHFall::Iterations; ++Pass)
	{
		if (Muscle > 0.0 && (Pass % 5) == 0)
		{
			HoldPose(Muscle);
		}
		for (const FLink& Link : Links)
		{
			SolveLink(Link);
		}
		for (const FLink& Contact : Contacts)
		{
			const FVector Between = Nodes[Contact.B].Position - Nodes[Contact.A].Position;
			const double Distance = Between.Size();
			if (Distance < Contact.Minimum && Distance > 1.0e-6)
			{
				// Parts resting on each other are moved apart without being thrown apart.
				FNode& A = Nodes[Contact.A];
				FNode& B = Nodes[Contact.B];
				const FVector Push = Between * ((Contact.Minimum - Distance) / Distance * 0.3 / (A.InverseMass + B.InverseMass));
				A.Position -= Push * A.InverseMass;
				A.Previous -= Push * A.InverseMass;
				B.Position += Push * B.InverseMass;
				B.Previous += Push * B.InverseMass;
			}
		}
		Collide();
	}

	// Neighbours share their motion. Without this the lightest joints buzz against the ground.
	double Motion = 0.0;
	double Height = 0.0;
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		FNode& Node = Nodes[Index];
		if (Node.Parent != INDEX_NONE)
		{
			const FNode& Parent = Nodes[Node.Parent];
			const FVector Relative = (Node.Position - Node.Previous) - (Parent.Position - Parent.Previous);
			Node.Previous += Relative * 0.09;
		}
		Motion += (Node.Position - Node.Previous).SizeSquared() / (Seconds * Seconds * 2.0 * Node.InverseMass);
		Height += Node.Position.Z * AHFall::Gravity / Node.InverseMass;
	}

	// Limits that disagree can kick each other, and a corpse that jumps is worse than one that lies
	// oddly. Nothing dead gains energy: whatever the limits added is taken back out of the motion.
	double Slowing = 1.0;
	if (Motion + Height > Energy)
	{
		Slowing = FMath::Sqrt(FMath::Max(0.0, Energy - Height) / FMath::Max(1.0e-9, Motion));
		Motion *= Slowing * Slowing;
	}
	Energy = FMath::Min(Energy, Motion + Height);
	double Fastest = 0.0;
	for (FNode& Node : Nodes)
	{
		const FVector Move = (Node.Position - Node.Previous) * Slowing;
		Node.Previous = Node.Position - Move;
		Fastest = FMath::Max(Fastest, Move.Size() / Seconds);
	}
	StillSeconds = Fastest < 7.0 ? StillSeconds + Seconds : 0.0;
	bAtRest = StillSeconds > 0.25 || Elapsed > AHFall::LongestFallSeconds;
}

void FAHFallSolver::SolveLink(const FLink& Link)
{
	FNode& A = Nodes[Link.A];
	FNode& B = Nodes[Link.B];
	const FVector Between = B.Position - A.Position;
	const double Distance = Between.Size();
	const double Wanted = FMath::Clamp(Distance, Link.Minimum, Link.Maximum);
	if (Distance < 1.0e-6 || Wanted == Distance)
	{
		return;
	}
	const FVector Correction = Between * ((Distance - Wanted) / Distance * Link.Stiffness / (A.InverseMass + B.InverseMass));
	A.Position += Correction * A.InverseMass;
	B.Position -= Correction * B.InverseMass;
}

void FAHFallSolver::HoldPose(double Strength)
{
	UpdateRotations();
	for (const FBend& Bend : Bends)
	{
		FNode& Middle = Nodes[Bend.Middle];
		FNode& After = Nodes[Bend.After];
		const int32 Before = Nodes[Bend.Before].Joint;
		// Where this limb would be if the joint had kept the angle it died with.
		const FQuat Turn = Result[Before].Rotation * Start[Before].Rotation.Inverse();
		const FVector Wanted = Turn.RotateVector(Start[After.Joint].Position - Start[Middle.Joint].Position)
			- (After.Position - Middle.Position);
		const FVector Correction = Wanted * (Strength / (Middle.InverseMass + After.InverseMass));
		After.Position += Correction * After.InverseMass;
		Middle.Position -= Correction * Middle.InverseMass;
	}
}

void FAHFallSolver::Collide()
{
	for (FNode& Node : Nodes)
	{
		auto PushOut = [&Node](const FVector& Normal, double Depth)
		{
			// Anything deeper than a step's worth of travel is a bad starting overlap. Ease it out
			// without turning the correction into speed.
			const double Step = FMath::Min(Depth, 2.5);
			Node.Position += Normal * Step;
			const FVector Move = Node.Position - Node.Previous;
			const double Into = FVector::DotProduct(Move, Normal);
			if (Into > 0.0)
			{
				Node.Previous += Normal * Into;
			}
			const FVector Slide = Move - Normal * Into;
			const double Length = Slide.Size();
			if (Length > 1.0e-6)
			{
				Node.Previous += Slide * FMath::Min(1.0, (0.75 * Step + 0.012) / Length);
			}
		};

		FVector Normal;
		const double Ground = Surface.GetHeight(Node.Position, Normal);
		const double Depth = (Ground - Node.Position.Z) * Normal.Z + Node.Radius;
		if (Depth > 0.0)
		{
			PushOut(Normal, Depth);
		}
		for (const FAHFallSurface::FWall& Wall : Surface.Walls)
		{
			const double Inside = Node.Radius - FVector::DotProduct(Node.Position - Wall.Point, Wall.Normal);
			// Parts already behind the wall belong to a corner this flat plane does not describe.
			if (Inside > 0.0 && Inside < Node.Radius + 30.0)
			{
				PushOut(Wall.Normal, Inside);
			}
		}
	}
}

FQuat FAHFallSolver::FitRotation(int32 NodeIndex, const FQuat& Guess) const
{
	const FNode& Node = Nodes[NodeIndex];
	const FQuat Unturn = Start[Node.Joint].Rotation.Inverse();
	const FVector StartPosition = Start[Node.Joint].Position;
	if (Node.Children.IsEmpty())
	{
		return Guess;
	}
	if (Node.Children.Num() == 1)
	{
		const FNode& Child = Nodes[Node.Children[0]];
		const FVector From = Guess.RotateVector(Unturn.RotateVector(Start[Child.Joint].Position - StartPosition));
		const FVector To = Child.Position - Node.Position;
		if (From.SizeSquared() < 1.0e-6 || To.SizeSquared() < 1.0e-6)
		{
			return Guess;
		}
		const FQuat Swung = (FQuat::FindBetweenVectors(From, To) * Guess).GetNormalized();
		if (Child.Children.Num() != 1)
		{
			return Swung;
		}
		// Two points say where a thigh lies but not which way its knee faces. The shin does: turn
		// the thigh about its own length until the knee bends the way it was built to.
		const FVector Along = To.GetSafeNormal();
		const FVector ShinStart = Swung.RotateVector(Unturn.RotateVector(
			Start[Nodes[Child.Children[0]].Joint].Position - Start[Child.Joint].Position));
		const FVector ShinNow = Nodes[Child.Children[0]].Position - Child.Position;
		const FVector FacingStart = ShinStart - Along * FVector::DotProduct(ShinStart, Along);
		const FVector FacingNow = ShinNow - Along * FVector::DotProduct(ShinNow, Along);
		const double Certainty = AHFall::Smooth(0.10, 0.40, FacingStart.Size() / FMath::Max(1.0e-6, ShinStart.Size()))
			* AHFall::Smooth(0.10, 0.40, FacingNow.Size() / FMath::Max(1.0e-6, ShinNow.Size()));
		if (Certainty <= 0.0)
		{
			return Swung;
		}
		const double Angle = FMath::Atan2(FVector::DotProduct(FVector::CrossProduct(FacingStart, FacingNow), Along),
			FVector::DotProduct(FacingStart, FacingNow));
		return (FQuat(Along, FMath::Clamp(Angle, -1.3, 1.3) * Certainty) * Swung).GetNormalized();
	}
	// Turns the joint until its limbs, as it died holding them, line up with where they are now.
	FQuat Fitted = Guess;
	for (int32 Pass = 0; Pass < 6; ++Pass)
	{
		FVector Torque = FVector::ZeroVector;
		double Agreement = 1.0e-6;
		for (const int32 ChildIndex : Node.Children)
		{
			const FNode& Child = Nodes[ChildIndex];
			const FVector From = Fitted.RotateVector(Unturn.RotateVector(Start[Child.Joint].Position - StartPosition));
			const FVector To = Child.Position - Node.Position;
			Torque += FVector::CrossProduct(From, To);
			Agreement += FMath::Abs(FVector::DotProduct(From, To));
		}
		const FVector Turn = Torque / Agreement;
		if (Turn.SizeSquared() < 1.0e-10)
		{
			break;
		}
		Fitted = (AHFall::FromRotationVector(Turn) * Fitted).GetNormalized();
	}
	return Fitted;
}

void FAHFallSolver::UpdateRotations()
{
	Result[Trunk].Position = Nodes[0].Position;
	Result[Trunk].Rotation = FitRotation(0, Result[Trunk].Rotation);
	auto Ride = [this](int32 Joint, int32 Carrier)
	{
		const FQuat Turn = Result[Carrier].Rotation * Start[Carrier].Rotation.Inverse();
		Result[Joint].Position = Result[Carrier].Position
			+ Turn.RotateVector(Start[Joint].Position - Start[Carrier].Position);
		Result[Joint].Rotation = (Turn * Start[Joint].Rotation).GetNormalized();
	};
	for (int32 Joint = Trunk + 1; Joint < Start.Num(); ++Joint)
	{
		if (!OnTrunk[Joint])
		{
			continue;
		}
		const int32 NodeIndex = JointToNode[Joint];
		const int32 Parent = JointParents[Joint];
		if (NodeIndex == INDEX_NONE)
		{
			Ride(Joint, Parent);
			continue;
		}
		const FQuat ParentTurn = Result[Parent].Rotation * Start[Parent].Rotation.Inverse();
		Result[Joint].Position = Nodes[NodeIndex].Position;
		Result[Joint].Rotation = FitRotation(NodeIndex, (ParentTurn * Start[Joint].Rotation).GetNormalized());
	}
	for (int32 Joint = 0; Joint < Start.Num(); ++Joint)
	{
		if (!OnTrunk[Joint] && Carriers[Joint] != INDEX_NONE)
		{
			Ride(Joint, Carriers[Joint]);
		}
	}
}

void FAHBodyReaction::Reset()
{
	Springs.Reset();
}

void FAHBodyReaction::AddHit(TConstArrayView<int32> Chain, const FVector& Axis, double PeakRadians)
{
	double Share = 0.5;
	for (const int32 Joint : Chain)
	{
		FSpring* Spring = Springs.FindByPredicate([Joint](const FSpring& Each) { return Each.Joint == Joint; });
		if (!Spring)
		{
			Spring = &Springs.AddDefaulted_GetRef();
			Spring->Joint = Joint;
		}
		// A spring started at rest peaks a little under half of its first speed over its rate.
		Spring->Speed += Axis * (PeakRadians * Share * AHFall::SpringRate * 1.9);
		Share *= 0.62;
	}
}

void FAHBodyReaction::Advance(double Seconds)
{
	double Left = FMath::Clamp(Seconds, 0.0, 0.25);
	while (Left > 0.0)
	{
		const double Step = FMath::Min(Left, 1.0 / 120.0);
		Left -= Step;
		for (FSpring& Spring : Springs)
		{
			Spring.Speed += (Spring.Offset * -(AHFall::SpringRate * AHFall::SpringRate)
				- Spring.Speed * (2.0 * AHFall::SpringDamping * AHFall::SpringRate)) * Step;
			Spring.Offset = (Spring.Offset + Spring.Speed * Step).GetClampedToMaxSize(AHFall::LargestBend);
		}
	}
	Springs.RemoveAll([](const FSpring& Spring)
	{
		return Spring.Offset.SizeSquared() < 1.0e-6 && Spring.Speed.SizeSquared() < 1.0e-4;
	});
}

FVector FAHBodyReaction::GetRotation(int32 Joint) const
{
	const FSpring* Spring = Springs.FindByPredicate([Joint](const FSpring& Each) { return Each.Joint == Joint; });
	return Spring ? Spring->Offset : FVector::ZeroVector;
}
