#pragma once

#include "CoreMinimal.h"

/**
 * Where the held weapon sits in front of the camera this frame.
 *
 * Pure functions of their inputs: no world, no components, no time. AAHWeaponBase owns the
 * smoothed state and feeds it in, so the pose can be asserted without spawning anything.
 *
 * Everything is in camera space: X forward, Y right, Z up. Offsets that must read the same
 * whatever axes a weapon mesh was authored on are applied in the parent's (camera's) frame,
 * on the left of the rest rotation.
 */
namespace AHViewmodel
{
	struct FPoseInputs
	{
		FVector HipOffset = FVector::ZeroVector;
		FRotator HipRotation = FRotator::ZeroRotator;
		FVector AimOffset = FVector::ZeroVector;
		FRotator AimRotation = FRotator::ZeroRotator;

		/** 0 at the hip, 1 fully on the sights. */
		float AimAlpha = 0.0f;
		/** 1 with the weapon lowered across the body for a sprint. */
		float SprintAlpha = 0.0f;
		/** 0..1 through a reload; negative when not reloading. */
		float ReloadProgress = -1.0f;
		/** Radians. One turn is two steps. */
		float BobPhase = 0.0f;
		/** 0 standing still, about 1 at walking speed. */
		float BobStrength = 0.0f;
		/** 1 on the frame a shot leaves, decaying to 0. */
		float KickAlpha = 0.0f;
		/** Lag behind the view, in degrees. */
		FRotator Sway = FRotator::ZeroRotator;
	};

	struct FPose
	{
		FVector Location = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
	};

	/** Down, hold, and back up. Zero at both ends so a reload can neither start nor end in a snap. */
	inline float ReloadEnvelope(float Progress)
	{
		if (Progress <= 0.0f || Progress >= 1.0f)
		{
			return 0.0f;
		}
		return FMath::SmoothStep(0.0f, 0.24f, Progress) * (1.0f - FMath::SmoothStep(0.76f, 1.0f, Progress));
	}

	/**
	 * Puts the top of the weapon's bounds on the view's centre line. Every iron sight is the
	 * highest thing on its rifle, so this lines up without a hand-tuned number per mesh.
	 * Assumes the mesh is authored with its barrel along +Y and up along +Z, which is what the
	 * -90 yaw of the hold rotation already assumes: under it, mesh +X lands on camera -Y.
	 */
	inline FVector AimOffsetFromBounds(const FVector& BoundsOrigin, const FVector& BoundsExtent, const FVector& Scale, float Forward, float SightClearance)
	{
		return FVector(
			Forward,
			BoundsOrigin.X * Scale.X,
			-(BoundsOrigin.Z + BoundsExtent.Z) * Scale.Z - SightClearance);
	}

	/**
	 * First person primitives are drawn with their own FOV and scale, so a point on the weapon
	 * is not on screen where its world position says. Given a camera-space point on the weapon,
	 * returns the camera-space point where the player sees it, for effects drawn in the world.
	 */
	inline FVector ToRenderedPosition(const FVector& CameraSpace, float ViewFOV, float FirstPersonFOV, float FirstPersonScale)
	{
		const float ViewTan = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(ViewFOV, 5.0f, 170.0f) * 0.5f));
		const float WeaponTan = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FirstPersonFOV, 5.0f, 170.0f) * 0.5f));
		const float Lateral = FirstPersonScale * ViewTan / WeaponTan;
		return FVector(CameraSpace.X * FirstPersonScale, CameraSpace.Y * Lateral, CameraSpace.Z * Lateral);
	}

	inline FPose Evaluate(const FPoseInputs& In)
	{
		const float Aim = FMath::Clamp(In.AimAlpha, 0.0f, 1.0f);
		const float Sprint = FMath::Clamp(In.SprintAlpha, 0.0f, 1.0f) * (1.0f - Aim);
		const float Reload = ReloadEnvelope(In.ReloadProgress);
		// On the sights the weapon IS the reticle: anything that moves it off centre is a lie
		// about where the round goes, so all idle motion is damped nearly out.
		const float Loose = 1.0f - 0.92f * Aim;

		FPose Pose;
		Pose.Location = FMath::Lerp(In.HipOffset, In.AimOffset, Aim);

		// Figure of eight: side to side once per two steps, down on every step.
		const float Bob = In.BobStrength * Loose * (1.0f + 0.9f * Sprint);
		Pose.Location.Y += FMath::Sin(In.BobPhase) * 0.55f * Bob;
		Pose.Location.Z -= FMath::Abs(FMath::Cos(In.BobPhase)) * 0.45f * Bob;

		Pose.Location += FVector(-3.0f, -4.0f, -4.5f) * Sprint;
		Pose.Location += FVector(-2.0f, -2.0f, -8.0f) * Reload;
		// Straight back into the shoulder. Less on the sights, or the rifle would hit the eye.
		Pose.Location.X -= 2.6f * In.KickAlpha * (1.0f - 0.45f * Aim);

		FRotator Added = FRotator::ZeroRotator;
		Added.Pitch += In.Sway.Pitch * Loose;
		Added.Yaw += In.Sway.Yaw * Loose;
		Added.Roll += FMath::Sin(In.BobPhase) * 0.8f * Bob;
		// Positive camera-space pitch lifts the muzzle. The old kick was negative, so every
		// round dipped the barrel while the camera climbed.
		Added.Pitch += 1.5f * In.KickAlpha * (1.0f - 0.7f * Aim);
		Added.Pitch -= 12.0f * Sprint;
		Added.Yaw -= 26.0f * Sprint;
		Added.Pitch += 16.0f * Reload;
		Added.Roll -= 24.0f * Reload;

		const FQuat Rest = FQuat::Slerp(FQuat(In.HipRotation), FQuat(In.AimRotation), Aim);
		Pose.Rotation = FQuat(Added) * Rest;
		return Pose;
	}
}
