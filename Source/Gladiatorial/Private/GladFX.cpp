#include "GladFX.h"
#include "GladAssets.h"
#include "GladArtSettings.h"
#include "GladiatorCharacter.h"
#include "GladiatorGameInstance.h"
#include "PlayerGladiator.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	const FLinearColor BloodColour(0.30f, 0.012f, 0.01f);
	const FLinearColor StainColour(0.16f, 0.01f, 0.008f);
	const FLinearColor SparkColour(1.0f, 0.78f, 0.32f);
	constexpr int32 MaxStains = 260;
	constexpr int32 MaxParticles = 400;
	constexpr int32 MaxVoices = 28;

	/** How loud each effect is relative to the others. */
	float BaseVolume(EGladSound S)
	{
		switch (S)
		{
		case EGladSound::SwingLight: return 0.35f;
		case EGladSound::SwingHeavy: return 0.45f;
		case EGladSound::HitFlesh: return 0.8f;
		case EGladSound::HitHeavy: return 1.f;
		case EGladSound::BlockWood: return 0.75f;
		case EGladSound::BlockMetal: return 0.6f;
		case EGladSound::Parry: return 0.8f;
		case EGladSound::Footstep: return 0.22f;
		case EGladSound::BodyFall: return 0.9f;
		case EGladSound::Roar: return 0.7f;
		case EGladSound::Coin: return 0.4f;
		case EGladSound::Click: return 0.3f;
		case EGladSound::PalusThock: return 0.7f;
		default: return 0.5f;
		}
	}

	const TCHAR* SoundName(EGladSound S)
	{
		static const TCHAR* Names[] = { TEXT("SwingLight"), TEXT("SwingHeavy"), TEXT("HitFlesh"), TEXT("HitHeavy"), TEXT("BlockWood"),
			TEXT("BlockMetal"), TEXT("Parry"), TEXT("Footstep"), TEXT("BodyFall"), TEXT("Roar"), TEXT("Coin"), TEXT("Click"), TEXT("PalusThock") };
		static_assert(UE_ARRAY_COUNT(Names) == (int32)EGladSound::Count, "keep in step with EGladSound");
		return Names[(int32)S];
	}

	const TCHAR* LoopName(EGladLoop L)
	{
		static const TCHAR* Names[] = { TEXT("Crowd"), TEXT("DayCountry"), TEXT("Night") };
		static_assert(UE_ARRAY_COUNT(Names) == (int32)EGladLoop::Count, "keep in step with EGladLoop");
		return Names[(int32)L];
	}

	/** A recorded replacement from Gladiatorial Art settings, if one is set. */
	USoundBase* Override(const TMap<FName, TSoftObjectPtr<USoundBase>>& Map, const TCHAR* Name)
	{
		const TSoftObjectPtr<USoundBase>* Slot = Map.Find(FName(Name));
		return Slot && !Slot->IsNull() ? Slot->LoadSynchronous() : nullptr;
	}

	int32 VariantCount(EGladSound S)
	{
		switch (S)
		{
		case EGladSound::Footstep: return 6;
		case EGladSound::SwingLight: case EGladSound::SwingHeavy: case EGladSound::HitFlesh:
		case EGladSound::HitHeavy: case EGladSound::BlockWood: case EGladSound::BlockMetal: return 4;
		case EGladSound::Roar: return 2;
		default: return 2;
		}
	}
}

UGladFXSubsystem* UGladFXSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UGladFXSubsystem>() : nullptr;
}

bool UGladFXSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UGladFXSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGladFXSubsystem, STATGROUP_Tickables);
}

void UGladFXSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	EnsureVisuals();
	EnsureAudio();
}

void UGladFXSubsystem::Deinitialize()
{
	for (UAudioComponent* C : LoopComps)
	{
		if (C) C->Stop();
	}
	LoopComps.Empty();
	Super::Deinitialize();
}

float UGladFXSubsystem::MasterVolume() const
{
	const UGladiatorGameInstance* GI = GetWorld() ? Cast<UGladiatorGameInstance>(GetWorld()->GetGameInstance()) : nullptr;
	return GI ? GI->Settings.MasterVolume : 0.8f;
}

bool UGladFXSubsystem::BloodOn() const
{
	const UGladiatorGameInstance* GI = GetWorld() ? Cast<UGladiatorGameInstance>(GetWorld()->GetGameInstance()) : nullptr;
	return !GI || GI->Settings.bBlood;
}

// ---------------------------------------------------------------------------------------------
// Visuals: one instanced mesh per particle kind, plus one for ground stains.

void UGladFXSubsystem::EnsureVisuals()
{
	UWorld* W = GetWorld();
	if (Host || !W) return;

	FActorSpawnParameters P;
	P.Name = TEXT("GladFX");
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Host = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	USceneComponent* Root = NewObject<USceneComponent>(Host, TEXT("Root"));
	Host->SetRootComponent(Root);
	Root->RegisterComponent();

	auto MakeISM = [this, Root](const TCHAR* Name, UStaticMesh* Mesh, const FLinearColor& C, bool bShadow) {
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Host, Name);
		I->SetupAttachment(Root);
		I->SetStaticMesh(Mesh);
		I->SetMaterial(0, GladAssets::MakeTint(Host, C));
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->SetCastShadow(bShadow);
		I->RegisterComponent();
		return I;
	};

	KindISMs.SetNum(KindCount);
	KindISMs[Blood] = MakeISM(TEXT("FX_Blood"), GladAssets::Sphere(), BloodColour, false);
	KindISMs[Spark] = MakeISM(TEXT("FX_Spark"), GladAssets::Sphere(), SparkColour, false);
	KindISMs[Dust] = MakeISM(TEXT("FX_Dust"), GladAssets::Sphere(), GladColours::Sand * 1.05f, false);
	KindISMs[Chip] = MakeISM(TEXT("FX_Chip"), GladAssets::Cube(), GladColours::WoodLight, true);
	StainISM = MakeISM(TEXT("FX_Stains"), GladAssets::Cylinder(), StainColour, false);
}

void UGladFXSubsystem::Spray(uint8 Kind, const FVector& At, const FVector& Dir, int32 Count, float Speed, float Spread, float GroundZ, bool bStains)
{
	const FVector D = Dir.GetSafeNormal();
	for (int32 i = 0; i < Count && Particles.Num() < MaxParticles; ++i)
	{
		FParticle Pa;
		Pa.Kind = Kind;
		Pa.Pos = At + FMath::VRand() * 4.f;
		const FVector Rand = FMath::VRand();
		Pa.Vel = (D + Rand * Spread).GetSafeNormal() * Speed * FMath::FRandRange(0.4f, 1.2f);
		Pa.GroundZ = GroundZ;
		Pa.bStains = bStains && FMath::FRand() < 0.6f;
		switch (Kind)
		{
		case Blood: Pa.Life = 1.6f; Pa.Size = FMath::FRandRange(0.025f, 0.06f); Pa.Vel.Z += FMath::FRandRange(80.f, 260.f); break;
		case Spark: Pa.Life = FMath::FRandRange(0.12f, 0.3f); Pa.Size = FMath::FRandRange(0.01f, 0.022f); break;
		case Dust: Pa.Life = FMath::FRandRange(0.5f, 0.9f); Pa.Size = FMath::FRandRange(0.12f, 0.25f); Pa.Vel *= 0.25f; Pa.Vel.Z = FMath::FRandRange(20.f, 70.f); break;
		case Chip: Pa.Life = 1.2f; Pa.Size = FMath::FRandRange(0.03f, 0.06f); Pa.Vel.Z += 150.f; break;
		default: break;
		}
		Particles.Add(Pa);
	}
}

void UGladFXSubsystem::AddStain(const FVector& At, float Scale)
{
	if (!StainISM) return;
	if (StainISM->GetInstanceCount() >= MaxStains)
	{
		StainISM->RemoveInstance(0);
		for (int32 i = GrowingPools.Num() - 1; i >= 0; --i)
		{
			if (--GrowingPools[i].Index < 0) GrowingPools.RemoveAt(i);
		}
	}
	const float Sx = Scale * FMath::FRandRange(0.8f, 1.4f);
	const float Sy = Scale * FMath::FRandRange(0.6f, 1.f);
	StainISM->AddInstance(FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), At + FVector(0, 0, 0.6f), FVector(Sx, Sy, 0.004f)), true);
}

void UGladFXSubsystem::ClearStains()
{
	if (StainISM) StainISM->ClearInstances();
	GrowingPools.Empty();
	Particles.Empty();
}

void UGladFXSubsystem::TickParticles(float Dt)
{
	for (int32 i = Particles.Num() - 1; i >= 0; --i)
	{
		FParticle& Pa = Particles[i];
		Pa.Age += Dt;
		const float Gravity = Pa.Kind == Dust ? 0.f : (Pa.Kind == Spark ? 400.f : 980.f);
		Pa.Vel.Z -= Gravity * Dt;
		if (Pa.Kind == Dust) Pa.Vel *= FMath::Max(0.f, 1.f - 2.f * Dt);
		Pa.Pos += Pa.Vel * Dt;

		bool bDone = Pa.Age >= Pa.Life;
		if (Pa.Kind != Dust && Pa.Pos.Z <= Pa.GroundZ)
		{
			if (Pa.Kind == Blood && Pa.bStains)
			{
				AddStain(FVector(Pa.Pos.X, Pa.Pos.Y, Pa.GroundZ), Pa.Size * FMath::FRandRange(4.f, 8.f));
			}
			if (Pa.Kind == Chip)
			{
				Pa.Pos.Z = Pa.GroundZ;
				Pa.Vel = FVector::ZeroVector;
			}
			else
			{
				bDone = true;
			}
		}
		if (bDone) Particles.RemoveAtSwap(i);
	}

	if (KindISMs.Num() != KindCount) return;
	TArray<FTransform> Xf[KindCount];
	for (const FParticle& Pa : Particles)
	{
		const float U = Pa.Age / Pa.Life;
		float S = Pa.Size;
		FRotator R = FRotator::ZeroRotator;
		FVector Scale(S);
		if (Pa.Kind == Dust)
		{
			S *= 0.6f + 1.4f * FMath::Sin(PI * FMath::Min(1.f, U * 0.9f + 0.05f));
			Scale = FVector(S, S, S * 0.7f);
		}
		else if (Pa.Kind == Chip)
		{
			R = FRotator(Pa.Age * 700.f, Pa.Age * 400.f, 0.f);
			Scale = FVector(S, S * 0.4f, S * 0.15f);
		}
		else
		{
			// Streaks: stretch droplets and sparks along their motion.
			const float Speed = Pa.Vel.Size();
			R = Pa.Vel.Rotation();
			Scale = FVector(S * (1.f + Speed / (Pa.Kind == Spark ? 120.f : 500.f)), S, S);
			if (Pa.Kind == Spark) Scale *= 1.f - U;
		}
		Xf[Pa.Kind].Add(FTransform(R, Pa.Pos, Scale));
	}
	for (int32 k = 0; k < KindCount; ++k)
	{
		UInstancedStaticMeshComponent* I = KindISMs[k];
		if (!I) continue;
		if (Xf[k].Num() == 0 && I->GetInstanceCount() == 0) continue;
		I->ClearInstances();
		if (Xf[k].Num() > 0) I->AddInstances(Xf[k], false, true);
	}

	// Pools under fallen fighters spread out over a few seconds.
	for (int32 i = GrowingPools.Num() - 1; i >= 0; --i)
	{
		FPool& Pool = GrowingPools[i];
		Pool.Age += Dt;
		FTransform T;
		if (StainISM && StainISM->GetInstanceTransform(Pool.Index, T, true))
		{
			const float S = Pool.MaxScale * FMath::Min(1.f, FMath::Sqrt(Pool.Age / 6.f));
			T.SetScale3D(FVector(S, S * 0.75f, 0.004f));
			StainISM->UpdateInstanceTransform(Pool.Index, T, true, true);
		}
		if (Pool.Age > 6.f) GrowingPools.RemoveAt(i);
	}
}

// ---------------------------------------------------------------------------------------------
// Audio: every sound is a procedural wave fed a pre-synthesized buffer.

void UGladFXSubsystem::EnsureAudio()
{
	if (bAudioReady) return;
	bAudioReady = true;

	SoundBank.SetNum((int32)EGladSound::Count);
	for (int32 s = 0; s < (int32)EGladSound::Count; ++s)
	{
		SoundBank[s] = GladSynth::MakeSound((EGladSound)s, VariantCount((EGladSound)s));
	}
	LoopBank.SetNum((int32)EGladLoop::Count);
	for (int32 l = 0; l < (int32)EGladLoop::Count; ++l)
	{
		LoopBank[l] = MakeShared<TArray<int16>, ESPMode::ThreadSafe>(GladSynth::MakeLoop((EGladLoop)l));
	}

#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("dumpaudio")))
	{
		DumpAudio();
	}
#endif

	Attenuation = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& A = Attenuation->Attenuation;
	A.bAttenuate = true;
	A.bSpatialize = true;
	A.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
	A.AttenuationShape = EAttenuationShape::Sphere;
	A.AttenuationShapeExtents = FVector(350.f, 0.f, 0.f);
	A.FalloffDistance = 4000.f;

	LoopComps.SetNum((int32)EGladLoop::Count);
	LoopVolume.Init(0.f, (int32)EGladLoop::Count);
	for (int32 l = 0; l < (int32)EGladLoop::Count; ++l)
	{
		LoopComps[l] = StartLoop((EGladLoop)l);
	}
}

UAudioComponent* UGladFXSubsystem::StartLoop(EGladLoop Loop)
{
	if (USoundBase* Recorded = Override(UGladArtSettings::Get()->LoopOverrides, LoopName(Loop)))
	{
		return UGameplayStatics::SpawnSound2D(this, Recorded, 0.001f, 1.f, 0.f, nullptr, false, false);
	}
	TSharedPtr<TArray<int16>, ESPMode::ThreadSafe> Data = LoopBank[(int32)Loop];
	USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(this);
	W->SetSampleRate(GladSynth::SampleRate);
	W->NumChannels = 1;
	W->Duration = INDEFINITELY_LOOPING_DURATION;
	W->bLooping = true;
	W->SoundGroup = SOUNDGROUP_Default;
	W->QueueAudio((const uint8*)Data->GetData(), Data->Num() * sizeof(int16));
	W->QueueAudio((const uint8*)Data->GetData(), Data->Num() * sizeof(int16));
	// Runs on the audio thread: only touches the immutable shared buffer and the thread-safe queue.
	W->OnSoundWaveProceduralUnderflow.BindLambda([Data](USoundWaveProcedural* Wave, int32 /*SamplesRequired*/) {
		Wave->QueueAudio((const uint8*)Data->GetData(), Data->Num() * sizeof(int16));
	});
	UAudioComponent* C = UGameplayStatics::SpawnSound2D(this, W, 0.001f, 1.f, 0.f, nullptr, false, false);
	return C;
}

void UGladFXSubsystem::PlayNow(EGladSound Sound, const FVector* Where, float Volume)
{
	if (!bAudioReady || !GetWorld()) return;
	const float Vol = Volume * BaseVolume(Sound) * MasterVolume();
	if (Vol <= 0.01f) return;
	if (Playing.Num() >= MaxVoices) return;

	if (USoundBase* Recorded = Override(UGladArtSettings::Get()->SoundOverrides, SoundName(Sound)))
	{
		if (Where) UGameplayStatics::PlaySoundAtLocation(this, Recorded, *Where, Vol, 1.f, 0.f, Attenuation);
		else UGameplayStatics::PlaySound2D(this, Recorded, Vol);
		return;
	}

	const TArray<TArray<int16>>& Variants = SoundBank[(int32)Sound];
	if (Variants.Num() == 0) return;
	// Never the same take twice in a row.
	int32& Last = LastVariant.FindOrAdd((uint8)Sound);
	int32 Pick = FMath::RandRange(0, Variants.Num() - 1);
	if (Variants.Num() > 1 && Pick == Last) Pick = (Pick + 1) % Variants.Num();
	Last = Pick;
	const TArray<int16>& Pcm = Variants[Pick];

	USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(this);
	W->SetSampleRate(GladSynth::SampleRate);
	W->NumChannels = 1;
	W->Duration = INDEFINITELY_LOOPING_DURATION;
	W->bLooping = false;
	W->SoundGroup = SOUNDGROUP_Default;
	W->QueueAudio((const uint8*)Pcm.GetData(), Pcm.Num() * sizeof(int16));

	UAudioComponent* C = Where
		? UGameplayStatics::SpawnSoundAtLocation(this, W, *Where, FRotator::ZeroRotator, Vol, 1.f, 0.f, Attenuation)
		: UGameplayStatics::SpawnSound2D(this, W, Vol);
	if (C)
	{
		Playing.Add({ C, FPlatformTime::Seconds() + Pcm.Num() / double(GladSynth::SampleRate) + 0.1 });
		LiveComps.Add(C);
	}
}

void UGladFXSubsystem::PlaySound(EGladSound Sound, const FVector& Where, float Volume)
{
	PlayNow(Sound, &Where, Volume);
}

void UGladFXSubsystem::PlayUISound(EGladSound Sound, float Volume)
{
	PlayNow(Sound, nullptr, Volume);
}

void UGladFXSubsystem::TickAudio(float RealDt)
{
	const double Now = FPlatformTime::Seconds();
	for (int32 i = Playing.Num() - 1; i >= 0; --i)
	{
		if (Now >= Playing[i].EndAt || !Playing[i].Comp)
		{
			if (UAudioComponent* C = Playing[i].Comp) C->Stop();
			LiveComps.Remove(Playing[i].Comp);
			Playing.RemoveAtSwap(i);
		}
	}
	for (int32 i = Delayed.Num() - 1; i >= 0; --i)
	{
		if (Now >= Delayed[i].At)
		{
			const FDelayed D = Delayed[i];
			Delayed.RemoveAtSwap(i);
			PlaySound(D.Sound, D.Where, D.Volume);
		}
	}
}

void UGladFXSubsystem::UpdateAtmosphere(bool bTown, float Hour, float CrowdLevel)
{
	if (LoopComps.Num() != (int32)EGladLoop::Count) return;
	const float Dawn = FMath::SmoothStep(5.5f, 7.5f, Hour);
	const float Dusk = 1.f - FMath::SmoothStep(19.f, 21.f, Hour);
	const float Daylight = FMath::Min(Dawn, Dusk);

	float Target[(int32)EGladLoop::Count];
	Target[(int32)EGladLoop::DayCountry] = Daylight * (bTown ? 0.25f : 0.6f) * (CrowdLevel > 0.f ? 0.3f : 1.f);
	Target[(int32)EGladLoop::Night] = (1.f - Daylight) * 0.5f * (CrowdLevel > 0.f ? 0.3f : 1.f);
	const float TownMurmur = bTown ? Daylight * 0.16f : 0.f;
	Target[(int32)EGladLoop::Crowd] = FMath::Max(TownMurmur, CrowdLevel * (0.5f + 0.5f * CrowdExcite));

	const float Dt = FApp::GetDeltaTime();
	const float Master = MasterVolume();
	for (int32 l = 0; l < (int32)EGladLoop::Count; ++l)
	{
		LoopVolume[l] = FMath::FInterpTo(LoopVolume[l], Target[l], Dt, 1.5f);
		if (UAudioComponent* C = LoopComps[l])
		{
			C->SetVolumeMultiplier(FMath::Max(0.001f, LoopVolume[l] * Master));
		}
	}
}

void UGladFXSubsystem::Excite(float Amount)
{
	const bool bBig = Amount >= 0.5f && CrowdExcite < 0.6f;
	CrowdExcite = FMath::Min(1.f, CrowdExcite + Amount);
	if (bBig && LoopVolume.IsValidIndex((int32)EGladLoop::Crowd) && LoopVolume[(int32)EGladLoop::Crowd] > 0.2f)
	{
		PlayUISound(EGladSound::Roar, 0.5f + 0.5f * Amount);
	}
}

// ---------------------------------------------------------------------------------------------
// Feel

void UGladFXSubsystem::HitStop(float RealSeconds, float Dilation)
{
	const UGladiatorGameInstance* GI = GetWorld() ? Cast<UGladiatorGameInstance>(GetWorld()->GetGameInstance()) : nullptr;
	if (GI && !GI->Settings.bHitStop) return;
	if (RealSeconds < HitStopLeft) return;
	HitStopLeft = RealSeconds;
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
}

void UGladFXSubsystem::Shake(float Trauma, const FVector& Where)
{
	const UGladiatorGameInstance* GI = GetWorld() ? Cast<UGladiatorGameInstance>(GetWorld()->GetGameInstance()) : nullptr;
	if (GI && !GI->Settings.bCameraShake) return;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	APlayerGladiator* P = PC ? Cast<APlayerGladiator>(PC->GetPawn()) : nullptr;
	if (!P) return;
	const float Dist = FVector::Dist(P->GetActorLocation(), Where);
	const float Falloff = FMath::Clamp(1.f - (Dist - 300.f) / 1500.f, 0.f, 1.f);
	P->AddTrauma(Trauma * Falloff);
}

void UGladFXSubsystem::AddFloatText(const FVector& Where, const FString& Text, const FLinearColor& Colour)
{
	FGladFloatText T;
	T.WorldPos = Where;
	T.Text = Text;
	T.Colour = Colour;
	FloatTexts.Add(T);
}

void UGladFXSubsystem::Tick(float DeltaTime)
{
	const float RealDt = FApp::GetDeltaTime();
	if (HitStopLeft > 0.f)
	{
		HitStopLeft -= RealDt;
		if (HitStopLeft <= 0.f)
		{
			HitStopLeft = 0.f;
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}
	CrowdExcite = FMath::Max(0.f, CrowdExcite - 0.25f * RealDt);

	for (int32 i = FloatTexts.Num() - 1; i >= 0; --i)
	{
		FloatTexts[i].Age += RealDt;
		FloatTexts[i].WorldPos.Z += 45.f * RealDt;
		if (FloatTexts[i].Age >= FloatTexts[i].Life) FloatTexts.RemoveAt(i);
	}

	TickParticles(DeltaTime);
	TickAudio(RealDt);
}

// ---------------------------------------------------------------------------------------------
// Combat events

void UGladFXSubsystem::OnSwing(AGladiatorCharacter* Who, bool bHeavy)
{
	if (!Who) return;
	PlaySound(bHeavy ? EGladSound::SwingHeavy : EGladSound::SwingLight, Who->GetActorLocation() + Who->GetActorForwardVector() * 60.f);
}

void UGladFXSubsystem::OnHit(AGladiatorCharacter* Attacker, AGladiatorCharacter* Victim, EGladHitResult Result, float Damage, bool bHeavy, bool bCrit, bool bKilled, bool bMetalShield, const TCHAR* Callout)
{
	if (!Victim) return;
	const FVector VLoc = Victim->GetActorLocation();
	const FVector ToAttacker = Attacker ? (Attacker->GetActorLocation() - VLoc).GetSafeNormal2D() : Victim->GetActorForwardVector();
	const FVector Impact = VLoc + ToAttacker * 28.f + FVector(0, 0, 30.f);
	const float GroundZ = VLoc.Z - 90.f;
	const bool bPlayerInvolved = Cast<APlayerGladiator>(Attacker) || Cast<APlayerGladiator>(Victim);
	const bool bPlayerHurt = Cast<APlayerGladiator>(Victim) != nullptr;
	const bool bBlood = BloodOn();

	switch (Result)
	{
	case EGladHitResult::Parried:
		PlaySound(EGladSound::Parry, Impact);
		Spray(Spark, Impact + ToAttacker * 20.f, ToAttacker + FVector(0, 0, 0.3f), 26, 900.f, 0.8f, GroundZ, false);
		HitStop(0.14f);
		Shake(0.35f, Impact);
		AddFloatText(Impact + FVector(0, 0, 60), TEXT("PARRY!"), FLinearColor(1.f, 0.85f, 0.3f));
		Excite(0.35f);
		break;

	case EGladHitResult::Blocked:
		PlaySound(bMetalShield ? EGladSound::BlockMetal : EGladSound::BlockWood, Impact);
		Spray(Spark, Impact + ToAttacker * 20.f, ToAttacker + FVector(0, 0, 0.4f), bHeavy ? 14 : 7, 650.f, 0.9f, GroundZ, false);
		if (!bMetalShield) Spray(Chip, Impact + ToAttacker * 20.f, ToAttacker, bHeavy ? 4 : 2, 300.f, 0.8f, GroundZ, false);
		HitStop(bHeavy ? 0.07f : 0.04f);
		Shake(bHeavy ? 0.25f : 0.1f, Impact);
		break;

	case EGladHitResult::GuardBroken:
		PlaySound(EGladSound::BlockWood, Impact);
		PlaySound(EGladSound::HitFlesh, Impact, 0.7f);
		Spray(Spark, Impact, ToAttacker + FVector(0, 0, 0.5f), 12, 700.f, 1.f, GroundZ, false);
		HitStop(0.1f);
		Shake(0.4f, Impact);
		AddFloatText(Impact + FVector(0, 0, 60), TEXT("Guard broken!"), FLinearColor(1.f, 0.5f, 0.3f));
		Excite(0.25f);
		break;

	case EGladHitResult::Hit:
	{
		PlaySound(bHeavy || bCrit ? EGladSound::HitHeavy : EGladSound::HitFlesh, Impact);
		const FVector Away = (-ToAttacker + FVector(0, 0, 0.35f));
		if (bBlood)
		{
			const int32 Drops = FMath::Clamp(int32(8 + Damage * 0.8f), 8, bKilled ? 45 : 32);
			Spray(Blood, Impact - ToAttacker * 30.f, Away, Drops, bHeavy ? 420.f : 300.f, 0.55f, GroundZ, true);
			Victim->AddWound(Impact - ToAttacker * 25.f);
		}
		else
		{
			Spray(Dust, Impact - ToAttacker * 20.f, Away, 5, 200.f, 0.6f, GroundZ, false);
		}
		const float Stop = bKilled ? 0.f : (bHeavy ? 0.1f : 0.06f) + (bCrit ? 0.04f : 0.f);
		if (Stop > 0.f) HitStop(Stop);
		Shake((bHeavy ? 0.45f : 0.22f) + (bPlayerHurt ? 0.15f : 0.f) + (bCrit ? 0.1f : 0.f), Impact);
		if (Callout) AddFloatText(Impact + FVector(0, 0, 60), Callout, FLinearColor(1.f, 0.8f, 0.3f));
		else if (bCrit) AddFloatText(Impact + FVector(0, 0, 60), TEXT("Critical!"), FLinearColor(1.f, 0.35f, 0.25f));
		Excite(bHeavy || bCrit ? 0.3f : 0.12f);
		break;
	}
	}

	if (bKilled)
	{
		// A moment of slow motion, the body falls, the crowd erupts.
		HitStop(0.9f, 0.25f);
		Delayed.Add({ EGladSound::BodyFall, VLoc - FVector(0, 0, 80), 1.f, FPlatformTime::Seconds() + 0.9 });
		Spray(Dust, FVector(VLoc.X, VLoc.Y, GroundZ + 5.f), FVector::UpVector, 10, 250.f, 1.2f, GroundZ, false);
		if (bBlood && StainISM)
		{
			AddStain(FVector(VLoc.X, VLoc.Y, GroundZ) - ToAttacker * 60.f, 0.05f);
			GrowingPools.Add({ StainISM->GetInstanceCount() - 1, 0.f, 1.3f });
		}
		Excite(1.f);
	}
	(void)bPlayerInvolved;
}

void UGladFXSubsystem::OnPalusStruck(const FVector& Where, const FVector& FromDir, bool bHeavy)
{
	const FVector Impact = Where + FVector(0, 0, 40.f) - FromDir.GetSafeNormal2D() * 15.f;
	PlaySound(EGladSound::PalusThock, Impact, bHeavy ? 1.f : 0.8f);
	Spray(Chip, Impact, -FromDir.GetSafeNormal2D() + FVector(0, 0, 0.5f), bHeavy ? 6 : 3, 350.f, 0.7f, Where.Z - 90.f, false);
	HitStop(bHeavy ? 0.06f : 0.035f);
	Shake(bHeavy ? 0.18f : 0.08f, Impact);
}

void UGladFXSubsystem::OnFootstep(const FVector& Where, float Loudness)
{
	int32 Steps = 0;
	for (const FPlaying& P : Playing) Steps += P.Comp ? 1 : 0;
	if (Steps > MaxVoices - 6) return;  // steps are the first thing to drop
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			if (FVector::DistSquared(Pawn->GetActorLocation(), Where) > FMath::Square(1500.f)) return;
		}
	}
	PlaySound(EGladSound::Footstep, Where, Loudness);
}

void UGladFXSubsystem::OnDodge(const FVector& Where)
{
	Spray(Dust, Where, FVector::UpVector, 6, 150.f, 1.f, Where.Z, false);
	PlaySound(EGladSound::Footstep, Where, 1.6f);
}

void UGladFXSubsystem::DumpAudio() const
{
	// Development aid (-dumpaudio): write every synthesized sound to Saved/Audio as WAV.
	auto WriteWav = [](const FString& Path, const TArray<int16>& Pcm) {
		TArray<uint8> B;
		auto U32 = [&B](uint32 V) { B.Append((uint8*)&V, 4); };
		auto U16 = [&B](uint16 V) { B.Append((uint8*)&V, 2); };
		const uint32 DataBytes = Pcm.Num() * 2;
		B.Append((const uint8*)"RIFF", 4); U32(36 + DataBytes); B.Append((const uint8*)"WAVE", 4);
		B.Append((const uint8*)"fmt ", 4); U32(16); U16(1); U16(1); U32(GladSynth::SampleRate); U32(GladSynth::SampleRate * 2); U16(2); U16(16);
		B.Append((const uint8*)"data", 4); U32(DataBytes);
		B.Append((const uint8*)Pcm.GetData(), DataBytes);
		FFileHelper::SaveArrayToFile(B, *Path);
	};
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Audio");
	for (int32 s = 0; s < SoundBank.Num(); ++s)
	{
		for (int32 v = 0; v < SoundBank[s].Num(); ++v)
		{
			WriteWav(Dir / FString::Printf(TEXT("%s_%d.wav"), SoundName((EGladSound)s), v), SoundBank[s][v]);
		}
	}
	for (int32 l = 0; l < LoopBank.Num(); ++l)
	{
		WriteWav(Dir / FString::Printf(TEXT("Loop_%s.wav"), LoopName((EGladLoop)l)), *LoopBank[l]);
	}
}
