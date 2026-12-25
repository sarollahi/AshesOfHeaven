#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "AnimNodes/AnimNode_MultiWayBlend.h"
#include "Gameplay/Animation/AHFallSolver.h"
#include "Gameplay/Enemies/AHEnemyDefinition.h"
#include "AHCreatureAnimInstance.generated.h"

class UAnimSequenceBase;
class UPhysicsAsset;
class USkeletalMesh;

/** What the procedural layer needs to know about a skeleton, worked out once per mesh. */
struct ASHESOFHEAVEN_API FAHCreatureRig
{
	TArray<int32> Parents;
	TArray<FTransform> ReferenceLocals;
	/** Whether each bone shapes the visible mesh rather than being an animation handle. */
	TArray<bool> Skinned;
	int32 Trunk = INDEX_NONE;
	/** Back and neck bones above the hips, lowest first. Empty on bodies that carry no weapon. */
	TArray<int32> Spine;

	void Build(const USkeletalMesh* Mesh, const UPhysicsAsset* PhysicsAsset);
	/** The struck bone and the ones that carry it, nearest first. */
	void GetHitChain(int32 Bone, int32 Length, TArray<int32>& OutChain) const;
};

/** Everything that decides how one body falls. World space, centimetres per second. */
struct ASHESOFHEAVEN_API FAHFallRequest
{
	FVector Velocity = FVector::ZeroVector;
	FVector HitPoint = FVector::ZeroVector;
	FVector HitVelocity = FVector::ZeroVector;
	/** How far from the hit the push is still felt. */
	float HitReach = 60.0f;
	FVector Spin = FVector::ZeroVector;
	/** Ground and walls, relative to the mesh component's location. */
	FAHFallSurface Surface;
};

/** Lightweight native graph for imported creatures whose skeletons cannot share a mannequin ABP. */
USTRUCT()
struct ASHESOFHEAVEN_API FAHCreatureAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FAHCreatureAnimInstanceProxy() = default;
	explicit FAHCreatureAnimInstanceProxy(UAnimInstance* Instance)
		: FAnimInstanceProxy(Instance)
	{
	}

	virtual void Initialize(UAnimInstance* Instance) override;
	virtual void UpdateAnimationNode(const FAnimationUpdateContext& Context) override;
	virtual bool Evaluate(FPoseContext& Output) override;
	virtual void AddReferencedObjects(UAnimInstance* Instance, FReferenceCollector& Collector) override;

	void Configure(const FAHCreatureAnimationSet& Set, float StartPhase);
	void SetState(EAHCreatureAnimState State, float PlayRate);
	void SetWalkingBackwards(bool bBackwards) { bWalkingBackwards = bBackwards; }
	float GetPlaybackPhase(EAHCreatureAnimState State) const;

	void SetRig(TSharedPtr<const FAHCreatureRig> NewRig) { Rig = MoveTemp(NewRig); }
	void SetStance(const FVector& Up, const FVector& Right, float YawRadians, float PitchRadians);
	void AddHit(TConstArrayView<int32> Chain, const FVector& Axis, double PeakRadians) { Reaction.AddHit(Chain, Axis, PeakRadians); }
	void BeginFall(const FAHFallRequest& Request, const FTransform& ComponentToWorld);
	bool IsFalling() const { return FallStage != EFallStage::None; }
	bool IsFallAtRest() const { return FallStage == EFallStage::Falling && Fall.IsAtRest(); }

private:
	enum class EFallStage : uint8 { None, Requested, Primed, Falling };

	/** Local transforms to component space, for every bone the mesh has. */
	void ReadPose(const FCompactPose& Pose);
	void ApplyStance(FCompactPose& Pose);
	void AdvanceFall(FCompactPose& Pose, double Seconds);

	static constexpr int32 StateCount = 5;
	FAnimNode_MultiWayBlend BlendNode;
	FAnimNode_SequencePlayer_Standalone Players[StateCount];
	float Weights[StateCount] {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	EAHCreatureAnimState RequestedState = EAHCreatureAnimState::Idle;
	float RequestedPlayRate = 1.0f;
	float BlendSeconds = 0.16f;
	float RestartPhase = 0.0f;
	bool bRestartRequested = false;
	bool bWalkingBackwards = false;

	TSharedPtr<const FAHCreatureRig> Rig;
	FAHBodyReaction Reaction;
	FVector StanceUp = FVector::UpVector;
	FVector StanceRight = FVector::YAxisVector;
	float StanceYaw = 0.0f;
	float StancePitch = 0.0f;

	EFallStage FallStage = EFallStage::None;
	FAHFallSolver Fall;
	FAHFallRequest FallRequest;
	FTransform FallFrame = FTransform::Identity;
	double UnspentSeconds = 0.0;
	TArray<FTransform> PoseSpace;
	TArray<FAHJointPose> FallPrevious;
	TArray<FAHJointPose> FallPose;
};

/** Runtime owner for the native creature graph. Animation assets remain data-driven per archetype. */
UCLASS(Transient, NotBlueprintable)
class ASHESOFHEAVEN_API UAHCreatureAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UAHCreatureAnimInstance();

	/** StartPhase staggers the idle so a group does not breathe in step. */
	void Configure(const FAHCreatureAnimationSet& Set, float StartPhase = 0.0f);
	void SetCreatureState(EAHCreatureAnimState State, float PlayRate = 1.0f);
	float GetPlaybackPhase(EAHCreatureAnimState State) const;

	/**
	 * Turns the hips toward the direction of travel while the back keeps the weapon on target.
	 * @param BodyYawDegrees how far the hips are turned away from the way the body faces.
	 */
	void SetStance(float BodyYawDegrees, float AimPitchDegrees, bool bBackwards);
	/** Rocks the struck part of the body away from the shot. Strength 1 is one rifle round. */
	void AddHitReaction(FName Bone, const FVector& WorldPoint, const FVector& WorldDirection, float Strength);
	/** Lets the body drop from the pose it is in. False if this mesh cannot be simulated. */
	bool BeginFall(const FAHFallRequest& Request);
	bool IsFalling() const;
	bool IsFallAtRest() const;
	bool CarriesWeapon() const { return Rig.IsValid() && !Rig->Spine.IsEmpty(); }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	/** Finds the hips, back and solid parts the first time they are needed for this mesh. */
	bool PrepareRig();

	TSharedPtr<const FAHCreatureRig> Rig;
	TWeakObjectPtr<const USkeletalMesh> RigMesh;
	TWeakObjectPtr<const UPhysicsAsset> RigPhysics;

	/** Keeps the soft-reference results alive while the proxy evaluates them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> LoadedClips;
};
