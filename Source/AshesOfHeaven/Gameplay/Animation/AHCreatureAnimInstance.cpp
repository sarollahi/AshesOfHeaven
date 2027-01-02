#include "Gameplay/Animation/AHCreatureAnimInstance.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
	FQuat MakeCreatureTurn(const FVector& RotationVector)
	{
		const double Angle = RotationVector.Size();
		return Angle < 1.0e-6 ? FQuat::Identity : FQuat(RotationVector / Angle, Angle);
	}

	constexpr int32 ToIndex(EAHCreatureAnimState State)
	{
		return static_cast<int32>(State);
	}
}

void FAHCreatureRig::Build(const USkeletalMesh* Mesh, const UPhysicsAsset* PhysicsAsset)
{
	*this = FAHCreatureRig();
	if (!Mesh)
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	const int32 Count = Skeleton.GetNum();
	Parents.Reserve(Count);
	for (int32 Bone = 0; Bone < Count; ++Bone)
	{
		Parents.Add(Skeleton.GetParentIndex(Bone));
	}
	ReferenceLocals = Skeleton.GetRefBonePose();

	Skinned.Init(false, Count);
	bool bAnySkinned = false;
	if (const FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering())
	{
		for (const FSkeletalMeshLODRenderData& Level : RenderData->LODRenderData)
		{
			for (const FSkelMeshRenderSection& Section : Level.RenderSections)
			{
				for (const FBoneIndexType Bone : Section.BoneMap)
				{
					if (Skinned.IsValidIndex(Bone))
					{
						Skinned[Bone] = true;
						bAnySkinned = true;
					}
				}
			}
		}
	}
	if (!bAnySkinned)
	{
		Skinned.Init(true, Count);
	}

	TArray<bool> Solid;
	Solid.Init(false, Count);
	if (PhysicsAsset)
	{
		for (const USkeletalBodySetup* Setup : PhysicsAsset->SkeletalBodySetups)
		{
			const int32 Bone = Setup ? Skeleton.FindBoneIndex(Setup->BoneName) : INDEX_NONE;
			if (Solid.IsValidIndex(Bone))
			{
				Solid[Bone] = true;
			}
		}
	}
	Trunk = FAHFallSolver::FindTrunk(Parents, Skinned, Solid);

	// The back is whatever lies between the hips and the shoulders, found from the hand that
	// holds the weapon: climb until the arms and head meet, then come back down to the legs.
	const USkeletalMeshSocket* Grip = Mesh->FindSocket(TEXT("HandGrip_R"));
	int32 Hand = Grip ? Skeleton.FindBoneIndex(Grip->BoneName) : INDEX_NONE;
	if (const int32 GripBone = Skeleton.FindBoneIndex(TEXT("HandGrip_R")); !Grip && GripBone != INDEX_NONE)
	{
		// Our own creatures have the grip as a bone in the hand.
		Hand = Skeleton.GetParentIndex(GripBone);
	}
	if (Hand == INDEX_NONE || Trunk == INDEX_NONE)
	{
		return;
	}
	TArray<int32> Below;
	Below.Init(1, Count);
	for (int32 Bone = Count - 1; Bone > 0; --Bone)
	{
		Below[Parents[Bone]] += Below[Bone];
	}
	auto CarriesOtherLimb = [this, &Below, Count](int32 Bone, int32 OnPath)
	{
		for (int32 Child = Bone + 1; Child < Count; ++Child)
		{
			if (Parents[Child] == Bone && Child != OnPath && Below[Child] >= 3)
			{
				return true;
			}
		}
		return false;
	};
	bool bReachedShoulders = false;
	for (int32 From = Hand, Bone = Parents[Hand]; Bone != INDEX_NONE && Bone != Trunk; From = Bone, Bone = Parents[Bone])
	{
		const bool bBranches = CarriesOtherLimb(Bone, From);
		if (bReachedShoulders && bBranches)
		{
			// This one carries the legs too. Turning it would turn them with it.
			break;
		}
		bReachedShoulders |= bBranches;
		if (bReachedShoulders)
		{
			Spine.Insert(Bone, 0);
		}
	}
}

void FAHCreatureRig::GetHitChain(int32 Bone, int32 Length, TArray<int32>& OutChain) const
{
	OutChain.Reset();
	for (int32 Each = Bone; Parents.IsValidIndex(Each) && OutChain.Num() < Length; Each = Parents[Each])
	{
		if (Skinned[Each])
		{
			OutChain.Add(Each);
		}
		if (Each == Trunk)
		{
			break;
		}
	}
}

void FAHCreatureAnimInstanceProxy::Initialize(UAnimInstance* Instance)
{
	FAnimInstanceProxy::Initialize(Instance);

	BlendNode.ResetPoses();
	BlendNode.bAdditiveNode = false;
	BlendNode.bNormalizeAlpha = true;
	for (int32 Index = 0; Index < StateCount; ++Index)
	{
		BlendNode.AddPose();
		BlendNode.Poses[Index].SetLinkNode(&Players[Index]);
		Players[Index].SetLoopAnimation(Index <= ToIndex(EAHCreatureAnimState::Run));
		BlendNode.DesiredAlphas[Index] = Weights[Index];
	}
	BlendNode.Initialize_AnyThread(FAnimationInitializeContext(this));
}

void FAHCreatureAnimInstanceProxy::Configure(const FAHCreatureAnimationSet& Set, float StartPhase)
{
	UAnimSequenceBase* Clips[StateCount] {
		Set.Idle.Get(), Set.Walk.Get(), Set.Run.Get(), Set.Attack.Get(), Set.Death.Get()
	};
	for (int32 Index = 0; Index < StateCount; ++Index)
	{
		Players[Index].SetSequence(Clips[Index]);
		Players[Index].SetLoopAnimation(Index <= ToIndex(EAHCreatureAnimState::Run));
	}
	BlendSeconds = FMath::Clamp(Set.TransitionBlendSeconds, 0.04f, 0.5f);
	RequestedState = EAHCreatureAnimState::Idle;
	RequestedPlayRate = 1.0f;
	RestartPhase = FMath::Frac(FMath::Max(0.0f, StartPhase));
	bRestartRequested = true;
	bWalkingBackwards = false;
	Reaction.Reset();
	Fall.Reset();
	FallStage = EFallStage::None;
	UnspentSeconds = 0.0;
}

float FAHCreatureAnimInstanceProxy::GetPlaybackPhase(EAHCreatureAnimState State) const
{
	const int32 Index = ToIndex(State);
	if (Index < 0 || Index >= StateCount || !Players[Index].GetSequence()) return 0.0f;
	return Players[Index].GetAccumulatedTime() / FMath::Max(KINDA_SMALL_NUMBER, Players[Index].GetSequence()->GetPlayLength());
}

void FAHCreatureAnimInstanceProxy::SetState(EAHCreatureAnimState State, float PlayRate)
{
	const int32 StateIndex = ToIndex(State);
	if (StateIndex < 0 || StateIndex >= StateCount || !Players[StateIndex].GetSequence())
	{
		return;
	}
	if (State != RequestedState)
	{
		const bool bWasMoving = RequestedState == EAHCreatureAnimState::Walk || RequestedState == EAHCreatureAnimState::Run;
		const bool bIsMoving = State == EAHCreatureAnimState::Walk || State == EAHCreatureAnimState::Run;
		RestartPhase = bWasMoving && bIsMoving
			? FMath::Fmod(GetPlaybackPhase(RequestedState), 1.0f)
			: 0.0f;
	}
	bRestartRequested |= State != RequestedState || State == EAHCreatureAnimState::Attack
		|| State == EAHCreatureAnimState::Death;
	RequestedState = State;
	RequestedPlayRate = FMath::Clamp(PlayRate, 0.1f, 3.0f);
}

void FAHCreatureAnimInstanceProxy::UpdateAnimationNode(const FAnimationUpdateContext& Context)
{
	UpdateCounter.Increment();
	UnspentSeconds += Context.GetDeltaTime();
	const int32 RequestedIndex = ToIndex(RequestedState);
	const bool bStriding = RequestedState == EAHCreatureAnimState::Walk || RequestedState == EAHCreatureAnimState::Run;
	const float SignedPlayRate = bStriding && bWalkingBackwards ? -RequestedPlayRate : RequestedPlayRate;
	if (bRestartRequested)
	{
		Players[RequestedIndex].Initialize_AnyThread(FAnimationInitializeContext(this));
		if (const UAnimSequenceBase* Clip = Players[RequestedIndex].GetSequence())
		{
			Players[RequestedIndex].SetAccumulatedTime(RestartPhase * Clip->GetPlayLength());
		}
		Players[RequestedIndex].CacheBones_AnyThread(FAnimationCacheBonesContext(this));
		bRestartRequested = false;
		RestartPhase = 0.0f;
	}

	Players[RequestedIndex].SetPlayRate(SignedPlayRate);
	if (bStriding)
	{
		const int32 OtherIndex = RequestedState == EAHCreatureAnimState::Walk
			? ToIndex(EAHCreatureAnimState::Run) : ToIndex(EAHCreatureAnimState::Walk);
		const UAnimSequenceBase* Current = Players[RequestedIndex].GetSequence();
		const UAnimSequenceBase* Other = Players[OtherIndex].GetSequence();
		if (Current && Other && Weights[OtherIndex] > 0.0f)
		{
			// Both legs stay in phase during the crossfade, including rate-scaled source clips.
			Players[OtherIndex].SetAccumulatedTime(GetPlaybackPhase(RequestedState) * Other->GetPlayLength());
			Players[OtherIndex].SetPlayRate(SignedPlayRate * Current->RateScale * Other->GetPlayLength()
				/ FMath::Max(KINDA_SMALL_NUMBER, Current->GetPlayLength() * Other->RateScale));
		}
	}
	const float TransitionSeconds = RequestedState == EAHCreatureAnimState::Attack
		? FMath::Min(BlendSeconds, 0.09f) : BlendSeconds;
	const float WeightSpeed = 1.0f / FMath::Max(0.01f, TransitionSeconds);
	for (int32 Index = 0; Index < StateCount; ++Index)
	{
		const float Target = Index == RequestedIndex ? 1.0f : 0.0f;
		Weights[Index] = FMath::FInterpConstantTo(
			Weights[Index], Target, Context.GetDeltaTime(), WeightSpeed);
		BlendNode.DesiredAlphas[Index] = Weights[Index];
	}
	BlendNode.Update_AnyThread(Context);
}

bool FAHCreatureAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	BlendNode.Evaluate_AnyThread(Output);
	const double Seconds = UnspentSeconds;
	UnspentSeconds = 0.0;
	if (Rig.IsValid())
	{
		if (FallStage != EFallStage::Falling)
		{
			Reaction.Advance(Seconds);
			ApplyStance(Output.Pose);
		}
		if (FallStage != EFallStage::None)
		{
			AdvanceFall(Output.Pose, Seconds);
		}
	}
	return true;
}

void FAHCreatureAnimInstanceProxy::SetStance(const FVector& Up, const FVector& Right, float YawRadians, float PitchRadians)
{
	StanceUp = Up;
	StanceRight = Right;
	StanceYaw = YawRadians;
	StancePitch = PitchRadians;
}

void FAHCreatureAnimInstanceProxy::BeginFall(const FAHFallRequest& Request, const FTransform& ComponentToWorld)
{
	FallRequest = Request;
	FallFrame = ComponentToWorld;
	FallStage = EFallStage::Requested;
}

void FAHCreatureAnimInstanceProxy::ApplyStance(FCompactPose& Pose)
{
	const bool bStanding = FMath::IsNearlyZero(StanceYaw, 0.002f) && FMath::IsNearlyZero(StancePitch, 0.002f);
	if (bStanding && !Reaction.IsActive())
	{
		return;
	}
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const double SpineShare = Rig->Spine.IsEmpty() ? 0.0 : 1.0 / Rig->Spine.Num();
	TArray<FQuat, TInlineAllocator<256>> Turned;
	Turned.SetNumUninitialized(Pose.GetNumBones());
	for (const FCompactPoseBoneIndex Index : Pose.ForEachBoneIndex())
	{
		const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Index);
		const FQuat ParentTurn = Parent.IsValid() ? Turned[Parent.GetInt()] : FQuat::Identity;
		FQuat Rotation = ParentTurn * Pose[Index].GetRotation();

		const int32 Bone = Bones.MakeMeshPoseIndex(Index).GetInt();
		FQuat Extra = MakeCreatureTurn(Reaction.GetRotation(Bone));
		bool bChanged = Reaction.IsActive() && !Extra.IsIdentity();
		if (!bStanding && Bone == Rig->Trunk)
		{
			Extra = FQuat(StanceUp, StanceYaw) * Extra;
			bChanged = true;
		}
		else if (!bStanding && Rig->Spine.Contains(Bone))
		{
			// The back undoes the turn of the hips a little at every joint, then tips to aim.
			Extra = FQuat(StanceRight, -StancePitch * SpineShare) * FQuat(StanceUp, -StanceYaw * SpineShare) * Extra;
			bChanged = true;
		}
		if (bChanged)
		{
			Rotation = (Extra * Rotation).GetNormalized();
			Pose[Index].SetRotation((ParentTurn.Inverse() * Rotation).GetNormalized());
		}
		Turned[Index.GetInt()] = Rotation;
	}
}

void FAHCreatureAnimInstanceProxy::ReadPose(const FCompactPose& Pose)
{
	// Bones the current detail level leaves out still take part, in their reference pose.
	PoseSpace = Rig->ReferenceLocals;
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	for (const FCompactPoseBoneIndex Index : Pose.ForEachBoneIndex())
	{
		const int32 Bone = Bones.MakeMeshPoseIndex(Index).GetInt();
		if (PoseSpace.IsValidIndex(Bone))
		{
			PoseSpace[Bone] = Pose[Index];
		}
	}
	for (int32 Bone = 1; Bone < PoseSpace.Num(); ++Bone)
	{
		PoseSpace[Bone] = PoseSpace[Bone] * PoseSpace[Rig->Parents[Bone]];
	}
}

void FAHCreatureAnimInstanceProxy::AdvanceFall(FCompactPose& Pose, double Seconds)
{
	const FQuat FrameTurn = FallFrame.GetRotation();
	const FVector FrameScale = FallFrame.GetScale3D();
	if (FallStage != EFallStage::Falling)
	{
		ReadPose(Pose);
		TArray<FAHJointPose> Current;
		Current.Reserve(PoseSpace.Num());
		for (const FTransform& Bone : PoseSpace)
		{
			FAHJointPose& Joint = Current.AddDefaulted_GetRef();
			Joint.Position = FrameTurn.RotateVector(Bone.GetTranslation() * FrameScale);
			Joint.Rotation = (FrameTurn * Bone.GetRotation()).GetNormalized();
		}
		if (FallStage == EFallStage::Requested)
		{
			// One more animated frame shows which way every limb was already swinging.
			FallPrevious = MoveTemp(Current);
			FallStage = EFallStage::Primed;
			return;
		}
		if (!Fall.Build(Rig->Parents, Current, Rig->Skinned, Rig->Trunk))
		{
			FallStage = EFallStage::None;
			return;
		}
		Fall.Surface = FallRequest.Surface;
		Fall.InheritMotion(FallPrevious, Seconds);
		Fall.AddVelocity(FallRequest.Velocity);
		if (!FallRequest.HitVelocity.IsNearlyZero())
		{
			Fall.AddImpulse(Fall.FindNearestJoint(FallRequest.HitPoint - FallFrame.GetTranslation()),
				FallRequest.HitVelocity, FallRequest.HitReach);
		}
		Fall.AddSpin(FallRequest.Spin);
		FallPrevious.Empty();
		FallStage = EFallStage::Falling;
	}

	Fall.Advance(Seconds);
	Fall.GetPose(FallPose);
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	for (int32 Bone = 0; Bone < FallPose.Num(); ++Bone)
	{
		PoseSpace[Bone].SetTranslation(FrameTurn.UnrotateVector(FallPose[Bone].Position) / FrameScale);
		PoseSpace[Bone].SetRotation((FrameTurn.Inverse() * FallPose[Bone].Rotation).GetNormalized());
	}
	for (const FCompactPoseBoneIndex Index : Pose.ForEachBoneIndex())
	{
		const int32 Bone = Bones.MakeMeshPoseIndex(Index).GetInt();
		if (!PoseSpace.IsValidIndex(Bone))
		{
			continue;
		}
		const int32 Parent = Rig->Parents[Bone];
		Pose[Index] = Parent == INDEX_NONE ? PoseSpace[Bone] : PoseSpace[Bone].GetRelativeTransform(PoseSpace[Parent]);
		Pose[Index].NormalizeRotation();
	}
}

void FAHCreatureAnimInstanceProxy::AddReferencedObjects(
	UAnimInstance* Instance, FReferenceCollector& Collector)
{
	FAnimInstanceProxy::AddReferencedObjects(Instance, Collector);
	for (FAnimNode_SequencePlayer_Standalone& Player : Players)
	{
		Collector.AddPropertyReferencesWithStructARO(
			FAnimNode_SequencePlayer_Standalone::StaticStruct(), &Player);
	}
}

UAHCreatureAnimInstance::UAHCreatureAnimInstance()
{
	// The character drives this tiny graph on the game thread; avoiding a worker hand-off also
	// makes attack restarts deterministic when a melee timer and an animation update share a frame.
	bUseMultiThreadedAnimationUpdate = false;
}

void UAHCreatureAnimInstance::Configure(const FAHCreatureAnimationSet& Set, float StartPhase)
{
	LoadedClips = {Set.Idle.Get(), Set.Walk.Get(), Set.Run.Get(), Set.Attack.Get(), Set.Death.Get()};
	GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().Configure(Set, StartPhase);
}

bool UAHCreatureAnimInstance::PrepareRig()
{
	const USkeletalMeshComponent* Body = GetSkelMeshComponent();
	const USkeletalMesh* Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	const UPhysicsAsset* Physics = Body ? Body->GetPhysicsAsset() : nullptr;
	if (!Mesh)
	{
		return false;
	}
	if (!Rig.IsValid() || RigMesh.Get() != Mesh || RigPhysics.Get() != Physics)
	{
		TSharedRef<FAHCreatureRig> NewRig = MakeShared<FAHCreatureRig>();
		NewRig->Build(Mesh, Physics);
		Rig = NewRig;
		RigMesh = Mesh;
		RigPhysics = Physics;
		GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().SetRig(Rig);
	}
	return Rig->Parents.Num() > 0;
}

void UAHCreatureAnimInstance::SetStance(float BodyYawDegrees, float AimPitchDegrees, bool bBackwards)
{
	const USkeletalMeshComponent* Body = GetSkelMeshComponent();
	const AActor* Creature = Body ? Body->GetOwner() : nullptr;
	if (!Creature || !PrepareRig())
	{
		return;
	}
	const FQuat ToComponent = Body->GetComponentQuat().Inverse();
	FAHCreatureAnimInstanceProxy& Proxy = GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>();
	Proxy.SetWalkingBackwards(bBackwards);
	Proxy.SetStance(ToComponent.RotateVector(FVector::UpVector), ToComponent.RotateVector(Creature->GetActorRightVector()),
		FMath::DegreesToRadians(BodyYawDegrees), FMath::DegreesToRadians(AimPitchDegrees));
}

void UAHCreatureAnimInstance::AddHitReaction(
	FName Bone, const FVector& WorldPoint, const FVector& WorldDirection, float Strength)
{
	const USkeletalMeshComponent* Body = GetSkelMeshComponent();
	if (!Body || Strength <= 0.0f || WorldDirection.IsNearlyZero() || !PrepareRig())
	{
		return;
	}
	int32 Struck = Body->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Bone);
	if (Struck == INDEX_NONE)
	{
		Struck = Rig->Spine.IsEmpty() ? Rig->Trunk : Rig->Spine.Last();
	}
	TArray<int32> Chain;
	Rig->GetHitChain(Struck, 4, Chain);
	if (Chain.IsEmpty())
	{
		return;
	}
	// Lean about whichever axis carries the struck point along the line of the shot.
	const FVector Pivot = Body->GetBoneLocation(Body->GetBoneName(Chain.Last()));
	const FVector Arm = WorldPoint - Pivot;
	FVector Axis = FVector::CrossProduct(Arm, WorldDirection).GetSafeNormal();
	if (Arm.SizeSquared() < 64.0 || Axis.IsNearlyZero())
	{
		Axis = FVector::CrossProduct(FVector::UpVector, WorldDirection).GetSafeNormal();
	}
	GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().AddHit(
		Chain, Body->GetComponentQuat().UnrotateVector(Axis), 0.30 * FMath::Clamp(Strength, 0.4f, 2.0f));
}

bool UAHCreatureAnimInstance::BeginFall(const FAHFallRequest& Request)
{
	const USkeletalMeshComponent* Body = GetSkelMeshComponent();
	if (!Body || !PrepareRig() || Rig->Parents.Num() < 3 || Body->GetComponentScale().GetAbsMin() < 1.0e-4)
	{
		return false;
	}
	FAHCreatureAnimInstanceProxy& Proxy = GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>();
	if (!Proxy.IsFalling())
	{
		Proxy.BeginFall(Request, Body->GetComponentTransform());
	}
	return true;
}

bool UAHCreatureAnimInstance::IsFalling() const
{
	return GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().IsFalling();
}

bool UAHCreatureAnimInstance::IsFallAtRest() const
{
	return GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().IsFallAtRest();
}

void UAHCreatureAnimInstance::SetCreatureState(EAHCreatureAnimState State, float PlayRate)
{
	GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().SetState(State, PlayRate);
}

FAnimInstanceProxy* UAHCreatureAnimInstance::CreateAnimInstanceProxy()
{
	return new FAHCreatureAnimInstanceProxy(this);
}

float UAHCreatureAnimInstance::GetPlaybackPhase(EAHCreatureAnimState State) const
{
	return GetProxyOnGameThread<FAHCreatureAnimInstanceProxy>().GetPlaybackPhase(State);
}
