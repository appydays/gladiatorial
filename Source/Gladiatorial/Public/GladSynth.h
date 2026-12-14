#pragma once

#include "CoreMinimal.h"

/** Every sound effect in the game. All are synthesized at startup (see GladSynth.cpp). */
enum class EGladSound : uint8
{
	SwingLight,
	SwingHeavy,
	HitFlesh,
	HitHeavy,
	BlockWood,
	BlockMetal,
	Parry,
	Footstep,
	BodyFall,
	Roar,
	Coin,
	Click,
	PalusThock,
	Count
};

/** Seamless ambience loops. */
enum class EGladLoop : uint8
{
	Crowd,
	DayCountry,
	Night,
	Count
};

/**
 * Placeholder audio, generated in code so the project carries no binary assets.
 * Real recordings (Fab sound packs or a sound designer) replace these by pointing
 * UGladFXSubsystem at USoundBase assets instead. The calling code does not change.
 */
namespace GladSynth
{
	constexpr int32 SampleRate = 44100;

	/** Several slightly different takes of one sound, so repeats don't sound mechanical. */
	TArray<TArray<int16>> MakeSound(EGladSound Sound, int32 Variants);

	/** A loop whose end flows into its start. */
	TArray<int16> MakeLoop(EGladLoop Loop);
}
