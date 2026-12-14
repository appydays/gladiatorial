#include "GladSynth.h"

namespace
{
	constexpr float SR = (float)GladSynth::SampleRate;
	constexpr float TwoPi = 6.28318530718f;

	/** RBJ biquad, used as band-pass or low-pass. */
	struct FBiquad
	{
		float B0 = 1, B1 = 0, B2 = 0, A1 = 0, A2 = 0;
		float X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;

		void BandPass(float Freq, float Q)
		{
			const float W = TwoPi * FMath::Clamp(Freq, 20.f, SR * 0.45f) / SR;
			const float Alpha = FMath::Sin(W) / (2.f * Q);
			const float A0 = 1.f + Alpha;
			B0 = Alpha / A0; B1 = 0.f; B2 = -Alpha / A0;
			A1 = -2.f * FMath::Cos(W) / A0; A2 = (1.f - Alpha) / A0;
		}
		void LowPass(float Freq, float Q = 0.707f)
		{
			const float W = TwoPi * FMath::Clamp(Freq, 20.f, SR * 0.45f) / SR;
			const float Alpha = FMath::Sin(W) / (2.f * Q);
			const float C = FMath::Cos(W);
			const float A0 = 1.f + Alpha;
			B0 = (1.f - C) * 0.5f / A0; B1 = (1.f - C) / A0; B2 = B0;
			A1 = -2.f * C / A0; A2 = (1.f - Alpha) / A0;
		}
		float Run(float X)
		{
			const float Y = B0 * X + B1 * X1 + B2 * X2 - A1 * Y1 - A2 * Y2;
			X2 = X1; X1 = X; Y2 = Y1; Y1 = Y;
			return Y;
		}
	};

	/** Fast deterministic noise, so every run of the game sounds the same. */
	struct FNoise
	{
		uint32 State;
		explicit FNoise(uint32 Seed) : State(Seed * 747796405u + 2891336453u) {}
		float Next()
		{
			State ^= State << 13; State ^= State >> 17; State ^= State << 5;
			return (State & 0xFFFFFF) / float(0x7FFFFF) - 1.f;
		}
		float Range(float A, float B) { return A + (Next() * 0.5f + 0.5f) * (B - A); }
	};

	TArray<float> Buffer(float Seconds) { TArray<float> B; B.SetNumZeroed(FMath::Max(1, int32(Seconds * SR))); return B; }

	/** A struck object: a set of decaying sine partials. */
	void AddModes(TArray<float>& Out, const TArray<float>& Freqs, const TArray<float>& Amps, const TArray<float>& Decays, float Detune, float Gain, int32 Start = 0)
	{
		for (int32 m = 0; m < Freqs.Num(); ++m)
		{
			const float F = Freqs[m] * Detune;
			float Phase = 0.f;
			for (int32 i = Start; i < Out.Num(); ++i)
			{
				const float T = (i - Start) / SR;
				const float Env = FMath::Exp(-T / Decays[m]);
				if (Env < 0.0005f) break;
				Out[i] += FMath::Sin(Phase) * Amps[m] * Env * Gain;
				Phase += TwoPi * F / SR;
			}
		}
	}

	/** Filtered noise with an exponential decay: impacts, scuffs, clicks. */
	void AddNoiseBurst(TArray<float>& Out, FNoise& N, float LowPassHz, float Decay, float Gain, int32 Start = 0)
	{
		FBiquad F; F.LowPass(LowPassHz);
		for (int32 i = Start; i < Out.Num(); ++i)
		{
			const float T = (i - Start) / SR;
			const float Env = FMath::Exp(-T / Decay);
			if (Env < 0.0005f) break;
			Out[i] += F.Run(N.Next()) * Env * Gain;
		}
	}

	/** A falling sine "thump", the body of an impact. */
	void AddThump(TArray<float>& Out, float FromHz, float ToHz, float Decay, float Gain, int32 Start = 0)
	{
		float Phase = 0.f;
		for (int32 i = Start; i < Out.Num(); ++i)
		{
			const float T = (i - Start) / SR;
			const float Env = FMath::Exp(-T / Decay);
			if (Env < 0.0005f) break;
			const float F = ToHz + (FromHz - ToHz) * FMath::Exp(-T / 0.04f);
			Phase += TwoPi * F / SR;
			Out[i] += FMath::Sin(Phase) * Env * Gain;
		}
	}

	/** Air moving past a blade: band-passed noise sweeping up then down. */
	void AddSwing(TArray<float>& Out, FNoise& N, float LowHz, float HighHz, float Gain)
	{
		FBiquad F;
		const int32 Len = Out.Num();
		for (int32 i = 0; i < Len; ++i)
		{
			const float U = float(i) / Len;
			const float Shape = FMath::Sin(PI * FMath::Pow(U, 0.7f));
			if (i % 32 == 0) F.BandPass(LowHz + (HighHz - LowHz) * Shape, 1.4f);
			Out[i] += F.Run(N.Next()) * Shape * Shape * Gain;
		}
	}

	/** A crowd voice "aah": noise through three vowel formants. */
	struct FFormantVoice
	{
		FBiquad F1, F2, F3;
		FFormantVoice(float Scale) { F1.BandPass(650.f * Scale, 6.f); F2.BandPass(1150.f * Scale, 7.f); F3.BandPass(2600.f * Scale, 8.f); }
		float Run(float X) { return F1.Run(X) * 1.f + F2.Run(X) * 0.6f + F3.Run(X) * 0.25f; }
	};

	void FadeEdges(TArray<float>& B, float InSec, float OutSec)
	{
		const int32 In = FMath::Min(B.Num(), int32(InSec * SR));
		const int32 OutN = FMath::Min(B.Num(), int32(OutSec * SR));
		for (int32 i = 0; i < In; ++i) B[i] *= float(i) / In;
		for (int32 i = 0; i < OutN; ++i) B[B.Num() - 1 - i] *= float(i) / OutN;
	}

	TArray<int16> ToPCM(const TArray<float>& B, float TargetPeak = 0.85f)
	{
		float Peak = 0.0001f;
		for (float V : B) Peak = FMath::Max(Peak, FMath::Abs(V));
		const float Gain = TargetPeak / Peak;
		TArray<int16> Out;
		Out.SetNumUninitialized(B.Num());
		for (int32 i = 0; i < B.Num(); ++i)
		{
			// Gentle soft clip keeps loud layered hits from cracking.
			const float V = FMath::Clamp(B[i] * Gain, -1.f, 1.f);
			Out[i] = (int16)(V * 32000.f);
		}
		return Out;
	}

	/** Make a loop seamless: cross-fade the extra tail into the head. */
	TArray<float> MakeSeamless(const TArray<float>& Long, int32 LoopLen)
	{
		TArray<float> Out;
		Out.SetNumUninitialized(LoopLen);
		const int32 Fade = Long.Num() - LoopLen;
		for (int32 i = 0; i < LoopLen; ++i)
		{
			float V = Long[i];
			if (i < Fade)
			{
				const float A = float(i) / Fade;
				V = Long[i] * A + Long[LoopLen + i] * (1.f - A);
			}
			Out[i] = V;
		}
		return Out;
	}

	TArray<float> Make(EGladSound Sound, uint32 Seed)
	{
		FNoise N(Seed + 1);
		const float Detune = N.Range(0.95f, 1.05f);
		switch (Sound)
		{
		case EGladSound::SwingLight:
		{
			TArray<float> B = Buffer(0.24f);
			AddSwing(B, N, 500.f * Detune, 2600.f * Detune, 1.f);
			return B;
		}
		case EGladSound::SwingHeavy:
		{
			TArray<float> B = Buffer(0.42f);
			AddSwing(B, N, 280.f * Detune, 1500.f * Detune, 1.f);
			return B;
		}
		case EGladSound::HitFlesh:
		{
			TArray<float> B = Buffer(0.32f);
			AddThump(B, 150.f * Detune, 70.f, 0.09f, 1.f);
			AddNoiseBurst(B, N, 1400.f, 0.035f, 1.2f);
			AddNoiseBurst(B, N, 500.f, 0.09f, 0.9f, int32(0.01f * SR));
			return B;
		}
		case EGladSound::HitHeavy:
		{
			TArray<float> B = Buffer(0.5f);
			AddThump(B, 120.f * Detune, 45.f, 0.16f, 1.2f);
			AddNoiseBurst(B, N, 1800.f, 0.05f, 1.3f);
			AddNoiseBurst(B, N, 420.f, 0.16f, 1.1f, int32(0.012f * SR));
			return B;
		}
		case EGladSound::BlockWood:
		{
			TArray<float> B = Buffer(0.35f);
			AddModes(B, { 190.f, 430.f, 780.f, 1320.f }, { 1.f, 0.7f, 0.4f, 0.2f }, { 0.07f, 0.05f, 0.035f, 0.02f }, Detune, 1.f);
			AddNoiseBurst(B, N, 2500.f, 0.012f, 1.2f);
			// A little metal from the blade edge.
			AddModes(B, { 1850.f, 3120.f }, { 0.25f, 0.15f }, { 0.12f, 0.08f }, Detune, 0.6f);
			return B;
		}
		case EGladSound::BlockMetal:
		{
			TArray<float> B = Buffer(0.9f);
			AddModes(B, { 612.f, 1563.f, 2471.f, 3289.f, 4870.f }, { 1.f, 0.65f, 0.45f, 0.3f, 0.2f }, { 0.45f, 0.32f, 0.22f, 0.15f, 0.1f }, Detune, 0.8f);
			AddNoiseBurst(B, N, 6000.f, 0.006f, 1.5f);
			AddThump(B, 200.f, 120.f, 0.05f, 0.5f);
			return B;
		}
		case EGladSound::Parry:
		{
			TArray<float> B = Buffer(1.4f);
			AddModes(B, { 905.f, 2207.f, 3541.f, 5123.f, 6290.f }, { 1.f, 0.8f, 0.5f, 0.35f, 0.2f }, { 0.9f, 0.6f, 0.4f, 0.25f, 0.15f }, Detune, 0.8f);
			AddModes(B, { 911.f, 2219.f }, { 0.6f, 0.4f }, { 0.8f, 0.5f }, Detune, 0.6f);  // beating, a ringing shimmer
			AddNoiseBurst(B, N, 8000.f, 0.008f, 1.6f);
			return B;
		}
		case EGladSound::Footstep:
		{
			TArray<float> B = Buffer(0.16f);
			AddNoiseBurst(B, N, 900.f * Detune, 0.03f, 1.f);
			AddNoiseBurst(B, N, 2600.f, 0.012f, 0.35f, int32(0.015f * SR));
			AddThump(B, 90.f, 60.f, 0.03f, 0.5f);
			return B;
		}
		case EGladSound::BodyFall:
		{
			TArray<float> B = Buffer(0.8f);
			AddThump(B, 85.f, 40.f, 0.2f, 1.2f);
			AddNoiseBurst(B, N, 500.f, 0.18f, 1.f);
			AddNoiseBurst(B, N, 1500.f, 0.25f, 0.25f, int32(0.05f * SR));  // sand settling
			return B;
		}
		case EGladSound::Roar:
		{
			TArray<float> B = Buffer(3.2f);
			for (int32 v = 0; v < 6; ++v)
			{
				FFormantVoice Voice(N.Range(0.8f, 1.25f));
				const float Start = N.Range(0.f, 0.3f);
				for (int32 i = 0; i < B.Num(); ++i)
				{
					const float T = i / SR - Start;
					if (T < 0.f) continue;
					const float Env = FMath::Min(1.f, T / 0.35f) * FMath::Exp(-FMath::Max(0.f, T - 0.6f) / 0.9f);
					B[i] += Voice.Run(N.Next()) * Env;
				}
			}
			FadeEdges(B, 0.01f, 0.3f);
			return B;
		}
		case EGladSound::Coin:
		{
			TArray<float> B = Buffer(0.6f);
			AddModes(B, { 2093.f, 3136.f, 4186.f }, { 1.f, 0.6f, 0.4f }, { 0.18f, 0.12f, 0.08f }, Detune, 0.7f);
			AddModes(B, { 2349.f, 3520.f }, { 0.8f, 0.4f }, { 0.2f, 0.12f }, Detune, 0.6f, int32(0.08f * SR));
			return B;
		}
		case EGladSound::Click:
		{
			TArray<float> B = Buffer(0.05f);
			AddModes(B, { 1800.f, 3400.f }, { 1.f, 0.4f }, { 0.008f, 0.004f }, 1.f, 1.f);
			return B;
		}
		case EGladSound::PalusThock:
		{
			TArray<float> B = Buffer(0.3f);
			AddModes(B, { 140.f, 330.f, 610.f }, { 1.f, 0.6f, 0.3f }, { 0.08f, 0.05f, 0.03f }, Detune, 1.f);
			AddNoiseBurst(B, N, 1800.f, 0.015f, 1.f);
			return B;
		}
		default:
			return Buffer(0.05f);
		}
	}
}

TArray<TArray<int16>> GladSynth::MakeSound(EGladSound Sound, int32 Variants)
{
	TArray<TArray<int16>> Out;
	for (int32 v = 0; v < Variants; ++v)
	{
		const float Peak = Sound == EGladSound::Footstep ? 0.5f : (Sound == EGladSound::Click ? 0.4f : 0.85f);
		TArray<float> B = Make(Sound, uint32(Sound) * 977u + v * 131u);
		FadeEdges(B, 0.f, 0.01f);   // no click where a tail is cut off
		Out.Add(ToPCM(B, Peak));
	}
	return Out;
}

TArray<int16> GladSynth::MakeLoop(EGladLoop Loop)
{
	FNoise N(uint32(Loop) * 4099u + 7u);
	const float LoopSec = Loop == EGladLoop::Crowd ? 9.f : 12.f;
	const int32 LoopLen = int32(LoopSec * SR);
	TArray<float> B = Buffer(LoopSec + 1.f);  // one extra second to cross-fade

	switch (Loop)
	{
	case EGladLoop::Crowd:
	{
		// A murmuring mass of voices: many formant voices swelling and fading at random,
		// over a bed of low rumble.
		for (int32 v = 0; v < 14; ++v)
		{
			FFormantVoice Voice(N.Range(0.75f, 1.35f));
			const float Rate = N.Range(0.15f, 0.6f);
			const float Ph = N.Range(0.f, TwoPi);
			for (int32 i = 0; i < B.Num(); ++i)
			{
				const float T = i / SR;
				const float Env = FMath::Max(0.f, FMath::Sin(T * Rate * TwoPi + Ph)) * 0.8f + 0.2f;
				B[i] += Voice.Run(N.Next()) * Env;
			}
		}
		FBiquad Rumble; Rumble.LowPass(220.f);
		for (int32 i = 0; i < B.Num(); ++i) B[i] += Rumble.Run(N.Next()) * 2.5f;
		// Occasional shouts.
		for (int32 s = 0; s < 9; ++s)
		{
			FFormantVoice Voice(N.Range(0.9f, 1.5f));
			const int32 Start = int32(N.Range(0.f, LoopSec) * SR);
			const int32 Len = int32(N.Range(0.25f, 0.6f) * SR);
			for (int32 i = 0; i < Len && Start + i < B.Num(); ++i)
			{
				const float U = float(i) / Len;
				B[Start + i] += Voice.Run(N.Next()) * FMath::Sin(PI * U) * 2.f;
			}
		}
		break;
	}
	case EGladLoop::DayCountry:
	{
		// Wind in the trees plus songbirds.
		FBiquad Wind; Wind.LowPass(380.f);
		for (int32 i = 0; i < B.Num(); ++i)
		{
			const float T = i / SR;
			const float Gust = 0.55f + 0.45f * FMath::Sin(T * 0.21f * TwoPi) * FMath::Sin(T * 0.13f * TwoPi + 1.f);
			B[i] += Wind.Run(N.Next()) * Gust * 0.9f;
		}
		float T0 = 0.3f;
		while (T0 < LoopSec)
		{
			const float Base = N.Range(2600.f, 4200.f);
			const int32 Notes = FMath::RoundToInt(N.Range(2.f, 6.f));
			const float Amp = N.Range(0.05f, 0.14f);
			for (int32 k = 0; k < Notes; ++k)
			{
				const int32 Start = int32((T0 + k * 0.11f) * SR);
				const int32 Len = int32(0.07f * SR);
				float Phase = 0.f;
				for (int32 i = 0; i < Len && Start + i < B.Num(); ++i)
				{
					const float U = float(i) / Len;
					const float F = Base * (1.f + 0.35f * U) * (k % 2 ? 1.1f : 1.f);
					Phase += TwoPi * F / SR;
					B[Start + i] += FMath::Sin(Phase) * FMath::Sin(PI * U) * Amp;
				}
			}
			T0 += N.Range(0.8f, 2.6f);
		}
		break;
	}
	case EGladLoop::Night:
	{
		// Crickets: trains of fast chirps, plus a soft breeze.
		FBiquad Wind; Wind.LowPass(250.f);
		for (int32 i = 0; i < B.Num(); ++i) B[i] += Wind.Run(N.Next()) * 0.35f;
		for (int32 c = 0; c < 3; ++c)
		{
			const float F = N.Range(4200.f, 5200.f);
			const float Period = N.Range(0.6f, 1.1f);
			const float Off = N.Range(0.f, Period);
			const float Amp = N.Range(0.03f, 0.06f);
			float Phase = 0.f;
			for (int32 i = 0; i < B.Num(); ++i)
			{
				const float T = i / SR + Off;
				const float InTrain = FMath::Fmod(T, Period) < 0.22f ? 1.f : 0.f;
				const float Pulse = FMath::Max(0.f, FMath::Sin(T * 32.f * TwoPi));
				Phase += TwoPi * F / SR;
				B[i] += FMath::Sin(Phase) * InTrain * Pulse * Amp;
			}
		}
		break;
	}
	default:
		break;
	}

	return ToPCM(MakeSeamless(B, LoopLen), 0.6f);
}
