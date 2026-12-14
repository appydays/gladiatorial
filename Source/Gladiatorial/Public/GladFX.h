#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GladSynth.h"
#include "GladFX.generated.h"

class AGladiatorCharacter;
class UInstancedStaticMeshComponent;
class UAudioComponent;
class USoundAttenuation;
class USoundWaveProcedural;

/** What happened when a blow arrived. */
enum class EGladHitResult : uint8
{
	Hit,
	Blocked,
	GuardBroken,
	Parried
};

struct FGladFloatText
{
	FVector WorldPos;
	FString Text;
	FLinearColor Colour;
	float Life = 1.2f;
	float Age = 0.f;
};

/**
 * Game feel: sound, hit-stop, camera shake, blood and sparks, ground stains and the crowd.
 * Combat code reports what happened and this decides how it looks, sounds and feels.
 * The settings menu can turn blood, shake and hit-stop off (see FGladSettings).
 */
UCLASS()
class UGladFXSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UGladFXSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ---- Combat events ----
	/** Callout overrides the "Critical!" text, e.g. "Riposte!". */
	void OnHit(AGladiatorCharacter* Attacker, AGladiatorCharacter* Victim, EGladHitResult Result, float Damage, bool bHeavy, bool bCrit, bool bKilled, bool bMetalShield, const TCHAR* Callout = nullptr);
	void OnSwing(AGladiatorCharacter* Who, bool bHeavy);
	void OnPalusStruck(const FVector& Where, const FVector& FromDir, bool bHeavy);
	void OnFootstep(const FVector& Where, float Loudness);
	void OnDodge(const FVector& Where);

	// ---- Building blocks ----
	void PlaySound(EGladSound Sound, const FVector& Where, float Volume = 1.f);
	void PlayUISound(EGladSound Sound, float Volume = 1.f);
	void HitStop(float RealSeconds, float Dilation = 0.03f);
	void Shake(float Trauma, const FVector& Where);
	void AddFloatText(const FVector& Where, const FString& Text, const FLinearColor& Colour);
	void ClearStains();

	// ---- Atmosphere ----
	/** Called every frame by the game mode. Crowd level 0..1 (0 = no arena crowd). */
	void UpdateAtmosphere(bool bTown, float Hour, float CrowdLevel);
	/** A burst of crowd excitement (0..1), e.g. a heavy hit or a kill. */
	void Excite(float Amount);

	const TArray<FGladFloatText>& GetFloatTexts() const { return FloatTexts; }

private:
	struct FParticle
	{
		FVector Pos;
		FVector Vel;
		float Age = 0.f;
		float Life = 1.f;
		float Size = 1.f;
		float GroundZ = 0.f;
		uint8 Kind = 0;
		bool bStains = false;
	};
	struct FPool { int32 Index; float Age; float MaxScale; };
	struct FPlaying { TObjectPtr<UAudioComponent> Comp; double EndAt; };
	struct FDelayed { EGladSound Sound; FVector Where; float Volume; double At; };

	enum EKind : uint8 { Blood, Spark, Dust, Chip, KindCount };

	void EnsureVisuals();
	void EnsureAudio();
	void DumpAudio() const;
	float MasterVolume() const;
	bool BloodOn() const;
	float GroundBelow(const FVector& At, const AActor* Ignore) const;
	void Spray(uint8 Kind, const FVector& At, const FVector& Dir, int32 Count, float Speed, float Spread, float GroundZ, bool bStains);
	void AddStain(const FVector& At, float Scale);
	void TickParticles(float Dt);
	void TickAudio(float RealDt);
	UAudioComponent* StartLoop(EGladLoop Loop);
	void PlayNow(EGladSound Sound, const FVector* Where, float Volume);

	UPROPERTY() TObjectPtr<AActor> Host;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> KindISMs;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> StainISM;
	UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> LoopComps;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> LiveComps;

	TArray<FParticle> Particles;
	TArray<FPool> GrowingPools;
	TArray<FPlaying> Playing;
	TArray<FDelayed> Delayed;
	TArray<FGladFloatText> FloatTexts;
	TArray<TArray<TArray<int16>>> SoundBank;
	TArray<TSharedPtr<TArray<int16>, ESPMode::ThreadSafe>> LoopBank;
	TArray<float> LoopVolume;
	TMap<uint8, int32> LastVariant;

	float HitStopLeft = 0.f;
	float CrowdExcite = 0.f;
	bool bAudioReady = false;
};
