#pragma once

#include "CoreMinimal.h"

/**
 * Player-facing options that the engine's own GameUserSettings has no field for. Stored in
 * GameUserSettings.ini next to the invert-look preference and cached after the first read,
 * because the look and camera paths ask every frame. Setters clamp, so a hand-edited or
 * corrupt ini cannot produce an unplayable value.
 */
namespace AHPlayerPreferences
{
	constexpr float MinLookSensitivity = 0.2f;
	constexpr float MaxLookSensitivity = 3.0f;
	constexpr float MinFieldOfView = 70.0f;
	constexpr float MaxFieldOfView = 110.0f;
	constexpr float DefaultFieldOfView = 90.0f;

	ASHESOFHEAVEN_API float GetLookSensitivity();
	ASHESOFHEAVEN_API void SetLookSensitivity(float Value);

	/** Horizontal field of view at the hip, in degrees. */
	ASHESOFHEAVEN_API float GetFieldOfView();
	ASHESOFHEAVEN_API void SetFieldOfView(float Value);

	/** 0..1 slider position, not gain. Setting it applies immediately. */
	ASHESOFHEAVEN_API float GetMasterVolume();
	ASHESOFHEAVEN_API void SetMasterVolume(float Value);

	/** Drops the muzzle light, which at full fire rate strobes the scene about twelve times a
	 *  second. Photosensitivity guidance puts the limit for large flashes at three. */
	ASHESOFHEAVEN_API bool GetReduceFlashes();
	ASHESOFHEAVEN_API void SetReduceFlashes(bool bReduce);

	/** The engine resets the device volume to 1 on every level change, so each world reapplies it. */
	ASHESOFHEAVEN_API void ApplyMasterVolume();
}
