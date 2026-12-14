#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GladiatorTypes.h"
#include "GladiatorCharacter.generated.h"

class UStaticMeshComponent;
class USceneComponent;

UENUM(BlueprintType)
enum class ECombatState : uint8
{
	Idle,
	LightAttack,
	HeavyAttack,
	Blocking,
	Dodging,
	Staggered,
	Working,    // a short "doing a chore / lifting" animation
	Dead
};

/**
 * Base for every person in the game: the player, arena opponents, the doctore and townsfolk.
 *
 * The body is assembled from primitive shapes on pivots (shoulders, hips, neck), and every
 * movement, from walking to sword cuts, blocks and dodge rolls, is animated procedurally in Tick.
 * This keeps the slice free of binary art. When skinned characters and motion-captured
 * animation arrive, the combat timing here (wind-up, impact, recovery) maps onto anim montages.
 */
UCLASS()
class AGladiatorCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AGladiatorCharacter();

	virtual void Tick(float DeltaSeconds) override;

	// ---- Identity and stats ----
	UPROPERTY(BlueprintReadOnly) FString DisplayName = TEXT("Gladiator");
	UPROPERTY(BlueprintReadOnly) EFighterStyle Style = EFighterStyle::Slave;
	UPROPERTY(BlueprintReadOnly) float Strength = 10.f;
	UPROPERTY(BlueprintReadOnly) float Constitution = 10.f;
	UPROPERTY(BlueprintReadOnly) float Agility = 10.f;
	UPROPERTY(BlueprintReadOnly) float Skill = 5.f;
	UPROPERTY(BlueprintReadOnly) int32 WeaponTier = 0;
	UPROPERTY(BlueprintReadOnly) int32 ArmourTier = 0;
	UPROPERTY(BlueprintReadOnly) float Health = 100.f;
	UPROPERTY(BlueprintReadOnly) float Stamina = 100.f;
	/** 0..1: injuries lower the health ceiling. */
	UPROPERTY(BlueprintReadOnly) float InjuryFraction = 0.f;
	/** Damage soaked during the current fight, used to work out injuries afterwards. */
	UPROPERTY(BlueprintReadOnly) float DamageTakenThisFight = 0.f;

	void InitStats(float InStr, float InCon, float InAgi, float InSkill, int32 InWeapon, int32 InArmour, float InInjuryFraction);

	float GetMaxHealth() const;
	float GetMaxStamina() const;
	float GetSpeedMultiplier() const;

	// ---- Appearance ----
	void BuildLook(EFighterStyle InStyle, const FLinearColor& Tunic, bool bFemale, bool bDarkSkin = false);
	void SetArmed(bool bInArmed);
	bool IsArmed() const { return bArmed; }
	/** Hide head and helmet from the owning camera, for first-person view. */
	void SetHeadHiddenForOwner(bool bHidden);

	// ---- Combat ----
	bool TryLightAttack();
	bool TryHeavyAttack();
	void SetBlocking(bool bWantsBlock);
	bool TryDodge(const FVector& WorldDirection);
	void StartWorking(float Duration);
	void ReceiveHit(AGladiatorCharacter* Attacker, float Damage, bool bHeavy, bool bCrit = false);
	/** Seconds since the guard went up: a blow that lands early in a fresh guard is parried. */
	float ParryWindow() const { return 0.16f + Agility / 600.f; }
	/** Was this fighter parried just now? Their next hit taken is a riposte. */
	bool IsOpenToRiposte() const;

	/** Blood marks on the body from this fight (cleared on Revive). */
	void AddWound(const FVector& WorldPos);
	void ClearWounds();
	void Revive(float HealthFraction);

	bool IsDead() const { return State == ECombatState::Dead; }
	bool IsBusy() const;
	bool IsWindingUp() const;
	bool IsBlocking() const { return State == ECombatState::Blocking; }
	ECombatState GetCombatState() const { return State; }

	/** Who this fighter is facing in the current bout (if any). */
	UPROPERTY() TWeakObjectPtr<AGladiatorCharacter> FocusTarget;

	/** Multiplier on walk speed, e.g. for sprinting. */
	float SpeedBoost = 1.f;

	/** In a sparring bout nobody dies: health stops at 1. */
	bool bNonLethal = false;
	/** Ambient townsfolk cannot be hurt. */
	bool bInvulnerable = false;

	/** Fired on any successful hit this character lands (attacker, victim, damage, blocked). */
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnHitLanded, AGladiatorCharacter*, AActor*, float, bool);
	FOnHitLanded OnHitLanded;

	/** Fired when this fighter parries a blow (defender, attacker). */
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnParry, AGladiatorCharacter*, AGladiatorCharacter*);
	FOnParry OnParry;

protected:
	virtual void BeginPlay() override;

	void UpdateCombat(float Dt);
	void UpdatePose(float Dt);
	void DoHitCheck(bool bHeavy);
	void EnterState(ECombatState NewState, float Duration);
	float AttackDuration(bool bHeavy) const;

	/** Swap the placeholder body for a skeletal mesh if one is set in Gladiatorial Art settings. */
	void ApplyArt(bool bFemale);
	void PlayStateMontage(ECombatState NewState, float Duration);
	/** True once a real skeletal mesh has replaced the primitive body. */
	bool bUseSkeletal = false;

	UStaticMeshComponent* MakePart(const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh,
		const FVector& Loc, const FRotator& Rot, const FVector& Scale);
	void Tint(UStaticMeshComponent* Part, const FLinearColor& Colour);

	// Skeleton of pivots
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Spine;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Neck;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ShoulderL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ShoulderR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> HipL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> HipR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> HandR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> HandL;

	// Visible parts
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Skirt;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Belt;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Hair;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Helmet;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Crest;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ArmL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ArmR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Manica;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LegL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LegR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Greave;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Blade;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Hilt;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Trident;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ShieldRound;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ShieldScutum;

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wounds;

	double BlockStartedAt = -10.0;
	double PrevBlockStartedAt = -10.0;
	double RiposteUntil = -10.0;
	bool bSwingSoundDone = false;
	float LastStepSign = 0.f;

	ECombatState State = ECombatState::Idle;
	float StateTime = 0.f;
	float StateDuration = 0.f;
	bool bHitDone = false;
	bool bArmed = false;
	bool bWantsBlock = false;
	bool bUsesScutum = false;
	bool bUsesTrident = false;
	bool bHasShield = true;
	float WalkPhase = 0.f;
	float StaminaRegenDelay = 0.f;
	float HitFlash = 0.f;
	FLinearColor TorsoColour = FLinearColor::White;
	FVector DodgeDirection = FVector::ZeroVector;

	// Smoothed pose (degrees)
	FRotator PoseShoulderL, PoseShoulderR, PoseHipL, PoseHipR, PoseSpine;
	float PoseBodyRoll = 0.f;   // used for the dodge roll and death fall
	float PoseBodyPitch = 0.f;
};
