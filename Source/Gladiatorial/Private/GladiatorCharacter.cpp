#include "GladiatorCharacter.h"
#include "GladAssets.h"
#include "Interactable.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "AIController.h"
#include "GladFX.h"
#include "GladArtSettings.h"
#include "PlayerGladiator.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
	constexpr float BaseWalkSpeed = 420.f;
	constexpr float LightCost = 12.f;
	constexpr float HeavyCost = 26.f;
	constexpr float DodgeCost = 20.f;

	float Ease(float T) { return T * T * (3.f - 2.f * T); }

	FRotator LerpRot(const FRotator& A, const FRotator& B, float T)
	{
		return FRotator(FMath::Lerp(A.Pitch, B.Pitch, T), FMath::Lerp(A.Yaw, B.Yaw, T), FMath::Lerp(A.Roll, B.Roll, T));
	}

	FRotator InterpRot(const FRotator& Current, const FRotator& Target, float Dt, float Speed)
	{
		const float A = FMath::Clamp(Dt * Speed, 0.f, 1.f);
		return LerpRot(Current, Target, A);
	}
}

AGladiatorCharacter::AGladiatorCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = BaseWalkSpeed;
	Move->BrakingDecelerationWalking = 1600.f;
	Move->GroundFriction = 8.f;
	Move->JumpZVelocity = 420.f;
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// The default skeletal mesh slot stays empty for now: see class comment.
	GetMesh()->SetVisibility(false);

	auto Pivot = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& Loc) {
		USceneComponent* C = CreateDefaultSubobject<USceneComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetRelativeLocation(Loc);
		return C;
	};

	BodyRoot = Pivot(TEXT("BodyRoot"), GetCapsuleComponent(), FVector(0, 0, -90));
	Spine = Pivot(TEXT("Spine"), BodyRoot, FVector(0, 0, 95));
	Neck = Pivot(TEXT("Neck"), Spine, FVector(0, 0, 62));
	ShoulderL = Pivot(TEXT("ShoulderL"), Spine, FVector(0, -27, 55));
	ShoulderR = Pivot(TEXT("ShoulderR"), Spine, FVector(0, 27, 55));
	HipL = Pivot(TEXT("HipL"), BodyRoot, FVector(0, -11, 92));
	HipR = Pivot(TEXT("HipR"), BodyRoot, FVector(0, 11, 92));
	HandR = Pivot(TEXT("HandR"), ShoulderR, FVector(0, 0, -62));
	HandL = Pivot(TEXT("HandL"), ShoulderL, FVector(0, 0, -58));
}

UStaticMeshComponent* AGladiatorCharacter::MakePart(const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh,
	const FVector& Loc, const FRotator& Rot, const FVector& Scale)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, Name);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Mesh);
	Part->SetRelativeLocation(Loc);
	Part->SetRelativeRotation(Rot);
	Part->SetRelativeScale3D(Scale);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->bCastDynamicShadow = true;
	Part->RegisterComponent();
	AddInstanceComponent(Part);
	return Part;
}

void AGladiatorCharacter::Tint(UStaticMeshComponent* Part, const FLinearColor& Colour)
{
	if (!Part) return;
	if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Colour);
	}
	else
	{
		Part->SetMaterial(0, GladAssets::MakeTint(Part, Colour));
	}
}

void AGladiatorCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!Torso)
	{
		BuildLook(Style, GladColours::Tunic, false);
	}
	Health = GetMaxHealth();
	Stamina = GetMaxStamina();
}

void AGladiatorCharacter::BuildLook(EFighterStyle InStyle, const FLinearColor& TunicColour, bool bFemale, bool bDarkSkin)
{
	Style = InStyle;
	const FLinearColor SkinC = bDarkSkin ? GladColours::SkinDark : GladColours::Skin;

	if (!Torso)
	{
		UStaticMesh* Cube = GladAssets::Cube();
		UStaticMesh* Sph = GladAssets::Sphere();
		UStaticMesh* Cyl = GladAssets::Cylinder();
		UStaticMesh* Cone = GladAssets::Cone();

		Torso = MakePart(TEXT("Torso"), Spine, Cube, FVector(0, 0, 30), FRotator::ZeroRotator, FVector(0.26f, 0.42f, 0.6f));
		Belt = MakePart(TEXT("Belt"), Spine, Cube, FVector(0, 0, 2), FRotator::ZeroRotator, FVector(0.29f, 0.45f, 0.08f));
		Skirt = MakePart(TEXT("Skirt"), Spine, Cone, FVector(0, 0, -14), FRotator::ZeroRotator, FVector(0.52f, 0.56f, 0.42f));
		Head = MakePart(TEXT("Head"), Neck, Sph, FVector(0, 0, 14), FRotator::ZeroRotator, FVector(0.24f, 0.22f, 0.27f));
		Hair = MakePart(TEXT("Hair"), Neck, Sph, FVector(-3, 0, 19), FRotator::ZeroRotator, FVector(0.25f, 0.24f, 0.22f));
		Helmet = MakePart(TEXT("Helmet"), Neck, Sph, FVector(0, 0, 16), FRotator::ZeroRotator, FVector(0.3f, 0.29f, 0.31f));
		Crest = MakePart(TEXT("Crest"), Neck, Cube, FVector(-2, 0, 33), FRotator::ZeroRotator, FVector(0.34f, 0.04f, 0.12f));
		ArmL = MakePart(TEXT("ArmL"), ShoulderL, Cyl, FVector(0, 0, -30), FRotator::ZeroRotator, FVector(0.1f, 0.1f, 0.62f));
		ArmR = MakePart(TEXT("ArmR"), ShoulderR, Cyl, FVector(0, 0, -30), FRotator::ZeroRotator, FVector(0.1f, 0.1f, 0.62f));
		Manica = MakePart(TEXT("Manica"), ShoulderR, Cyl, FVector(0, 0, -36), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.42f));
		LegL = MakePart(TEXT("LegL"), HipL, Cyl, FVector(0, 0, -45), FRotator::ZeroRotator, FVector(0.15f, 0.15f, 0.9f));
		LegR = MakePart(TEXT("LegR"), HipR, Cyl, FVector(0, 0, -45), FRotator::ZeroRotator, FVector(0.15f, 0.15f, 0.9f));
		Greave = MakePart(TEXT("Greave"), HipL, Cyl, FVector(0, 0, -68), FRotator::ZeroRotator, FVector(0.17f, 0.17f, 0.4f));
		Hilt = MakePart(TEXT("Hilt"), HandR, Cube, FVector(8, 0, 0), FRotator::ZeroRotator, FVector(0.03f, 0.05f, 0.15f));
		Blade = MakePart(TEXT("Blade"), HandR, Cube, FVector(44, 0, 0), FRotator::ZeroRotator, FVector(0.7f, 0.015f, 0.06f));
		Trident = MakePart(TEXT("Trident"), HandR, Cyl, FVector(30, 0, 0), FRotator(90, 0, 0), FVector(0.04f, 0.04f, 1.9f));
		ShieldRound = MakePart(TEXT("ShieldRound"), HandL, Cyl, FVector(12, 0, 0), FRotator(90, 0, 0), FVector(0.55f, 0.55f, 0.04f));
		ShieldScutum = MakePart(TEXT("ShieldScutum"), HandL, Cube, FVector(12, 0, 0), FRotator::ZeroRotator, FVector(0.06f, 0.62f, 0.95f));
	}

	const bool bGladiator = Style != EFighterStyle::Slave;
	const bool bHelm = bGladiator && Style != EFighterStyle::Tiro && Style != EFighterStyle::Retiarius;
	bUsesTrident = Style == EFighterStyle::Retiarius;
	bUsesScutum = Style == EFighterStyle::Murmillo || Style == EFighterStyle::Secutor || Style == EFighterStyle::Champion;
	bHasShield = !bUsesTrident;

	TorsoColour = bGladiator ? SkinC : TunicColour;
	Tint(Torso, TorsoColour);
	Tint(Belt, bGladiator ? GladColours::Bronze : GladColours::Wood);
	Tint(Skirt, bGladiator ? TunicColour : TunicColour * 0.9f);
	Tint(Head, SkinC);
	Tint(Hair, bFemale ? FLinearColor(0.12f, 0.06f, 0.03f) : FLinearColor(0.08f, 0.05f, 0.03f));
	Hair->SetRelativeScale3D(bFemale ? FVector(0.28f, 0.27f, 0.3f) : FVector(0.25f, 0.24f, 0.22f));
	Hair->SetRelativeLocation(bFemale ? FVector(-5, 0, 14) : FVector(-3, 0, 19));
	Tint(Helmet, Style == EFighterStyle::Champion ? FLinearColor(0.85f, 0.65f, 0.2f) : GladColours::Bronze);
	Tint(Crest, TunicColour);
	Tint(ArmL, SkinC);
	Tint(ArmR, SkinC);
	Tint(Manica, GladColours::Iron * 0.9f);
	Tint(LegL, SkinC);
	Tint(LegR, SkinC);
	Tint(Greave, GladColours::Bronze);
	Tint(Hilt, GladColours::Wood);
	Tint(Blade, GladColours::Iron);
	Tint(Trident, GladColours::WoodLight);
	Tint(ShieldRound, TunicColour * 0.8f);
	Tint(ShieldScutum, TunicColour);

	if (bFemale)
	{
		Torso->SetRelativeScale3D(FVector(0.25f, 0.38f, 0.58f));
	}

	Helmet->SetVisibility(bHelm);
	Crest->SetVisibility(bHelm && Style != EFighterStyle::Secutor);
	Hair->SetVisibility(!bHelm);
	Manica->SetVisibility(bGladiator);
	Greave->SetVisibility(bGladiator && Style != EFighterStyle::Retiarius);
	SetArmed(bArmed);
	ApplyArt(bFemale);
}

void AGladiatorCharacter::ApplyArt(bool bFemale)
{
	const UGladArtSettings* Art = UGladArtSettings::Get();
	if (!Art) return;

	TSoftObjectPtr<USkeletalMesh> Slot;
	if (Cast<APlayerGladiator>(this))
	{
		Slot = bFemale && !Art->HeroFemaleMesh.IsNull() ? Art->HeroFemaleMesh : Art->HeroMaleMesh;
	}
	else if (Style == EFighterStyle::Slave)
	{
		Slot = Art->TownsfolkMesh;
	}
	else
	{
		Slot = !Art->GladiatorMesh.IsNull() ? Art->GladiatorMesh : Art->HeroMaleMesh;
	}
	USkeletalMesh* Mesh = Slot.IsNull() ? nullptr : Slot.LoadSynchronous();
	if (!Mesh) return;   // keep the placeholder

	USkeletalMeshComponent* M = GetMesh();
	M->SetSkeletalMesh(Mesh);
	if (UClass* Anim = Art->AnimClass.IsNull() ? nullptr : Art->AnimClass.LoadSynchronous())
	{
		M->SetAnimInstanceClass(Anim);
	}
	M->SetRelativeLocationAndRotation(Art->MeshOffset, Art->MeshRotation);
	M->SetVisibility(true);
	M->SetOwnerNoSee(false);
	bUseSkeletal = true;

	// Hide the primitive body; keep the weapon and shield and move them to the hands.
	for (UStaticMeshComponent* C : { Torso.Get(), Belt.Get(), Skirt.Get(), Head.Get(), Hair.Get(), Helmet.Get(), Crest.Get(),
		ArmL.Get(), ArmR.Get(), Manica.Get(), LegL.Get(), LegR.Get(), Greave.Get() })
	{
		if (C) C->SetVisibility(false);
	}
	if (M->DoesSocketExist(Art->WeaponSocket))
	{
		HandR->AttachToComponent(M, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Art->WeaponSocket);
	}
	if (M->DoesSocketExist(Art->ShieldSocket))
	{
		HandL->AttachToComponent(M, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Art->ShieldSocket);
	}
}

void AGladiatorCharacter::PlayStateMontage(ECombatState NewState, float Duration)
{
	if (!bUseSkeletal) return;
	const UGladArtSettings* Art = UGladArtSettings::Get();
	const TSoftObjectPtr<UAnimMontage>* Slot = nullptr;
	switch (NewState)
	{
	case ECombatState::LightAttack: Slot = &Art->LightAttackMontage; break;
	case ECombatState::HeavyAttack: Slot = &Art->HeavyAttackMontage; break;
	case ECombatState::Blocking: Slot = &Art->BlockMontage; break;
	case ECombatState::Dodging: Slot = &Art->DodgeMontage; break;
	case ECombatState::Staggered: Slot = &Art->HitReactMontage; break;
	case ECombatState::Dead: Slot = &Art->DeathMontage; break;
	case ECombatState::Working: Slot = &Art->WorkMontage; break;
	default: break;
	}
	UAnimMontage* Montage = Slot && !Slot->IsNull() ? Slot->LoadSynchronous() : nullptr;
	if (!Montage)
	{
		// Back to locomotion when a state without a montage begins (e.g. Idle after a block).
		if (NewState == ECombatState::Idle) StopAnimMontage();
		return;
	}
	// Stretch the clip to the gameplay timing so balance never depends on the art.
	const float Rate = Duration > 0.f ? Montage->GetPlayLength() / Duration : 1.f;
	PlayAnimMontage(Montage, Rate);
}

void AGladiatorCharacter::SetArmed(bool bInArmed)
{
	bArmed = bInArmed;
	if (!Blade) return;
	Blade->SetVisibility(bArmed && !bUsesTrident);
	Hilt->SetVisibility(bArmed && !bUsesTrident);
	Trident->SetVisibility(bArmed && bUsesTrident);
	ShieldRound->SetVisibility(bArmed && bHasShield && !bUsesScutum);
	ShieldScutum->SetVisibility(bArmed && bHasShield && bUsesScutum);
}

void AGladiatorCharacter::SetHeadHiddenForOwner(bool bHidden)
{
	for (UStaticMeshComponent* C : { Head.Get(), Hair.Get(), Helmet.Get(), Crest.Get(), Torso.Get() })
	{
		if (C) C->SetOwnerNoSee(bHidden);
	}
	for (UStaticMeshComponent* W : Wounds)
	{
		if (W) W->SetOwnerNoSee(bHidden);
	}
}

void AGladiatorCharacter::InitStats(float InStr, float InCon, float InAgi, float InSkill, int32 InWeapon, int32 InArmour, float InInjuryFraction)
{
	Strength = InStr;
	Constitution = InCon;
	Agility = InAgi;
	Skill = InSkill;
	WeaponTier = InWeapon;
	ArmourTier = InArmour;
	InjuryFraction = FMath::Clamp(InInjuryFraction, 0.f, 0.66f);
	Health = GetMaxHealth();
	Stamina = GetMaxStamina();
	DamageTakenThisFight = 0.f;
}

float AGladiatorCharacter::GetMaxHealth() const
{
	return (80.f + Constitution * 2.f) * (1.f - InjuryFraction);
}

float AGladiatorCharacter::GetMaxStamina() const
{
	return 80.f + Constitution + Agility * 0.5f;
}

float AGladiatorCharacter::GetSpeedMultiplier() const
{
	return 1.f + Agility / 120.f;
}

bool AGladiatorCharacter::IsBusy() const
{
	return State == ECombatState::LightAttack || State == ECombatState::HeavyAttack || State == ECombatState::Dodging
		|| State == ECombatState::Staggered || State == ECombatState::Working || State == ECombatState::Dead;
}

bool AGladiatorCharacter::IsWindingUp() const
{
	if (State == ECombatState::LightAttack || State == ECombatState::HeavyAttack)
	{
		return !bHitDone;
	}
	return false;
}

float AGladiatorCharacter::AttackDuration(bool bHeavy) const
{
	return (bHeavy ? 1.15f : 0.62f) / FMath::Clamp(GetSpeedMultiplier(), 1.f, 1.5f);
}

void AGladiatorCharacter::EnterState(ECombatState NewState, float Duration)
{
	State = NewState;
	StateTime = 0.f;
	StateDuration = Duration;
	bHitDone = false;
	bSwingSoundDone = false;
	PlayStateMontage(NewState, Duration);
}

bool AGladiatorCharacter::IsOpenToRiposte() const
{
	return State == ECombatState::Staggered && GetWorld() && GetWorld()->GetTimeSeconds() < RiposteUntil;
}

void AGladiatorCharacter::AddWound(const FVector& WorldPos)
{
	if (!Spine || !Torso) return;
	if (bUseSkeletal)
	{
		// Real art should use a blood decal or a mask in the skin material; meanwhile pin a
		// small mark to the nearest bone.
		USkeletalMeshComponent* M = GetMesh();
		const FName Bone = M->FindClosestBone(WorldPos);
		if (Bone.IsNone() || Wounds.Num() >= 8) return;
		UStaticMeshComponent* W = NewObject<UStaticMeshComponent>(this);
		W->SetStaticMesh(GladAssets::Sphere());
		W->SetWorldLocation(M->GetBoneLocation(Bone) + (WorldPos - M->GetBoneLocation(Bone)).GetClampedToMaxSize(12.f));
		W->SetWorldScale3D(FVector(0.05f, 0.05f, 0.08f));
		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		W->SetCastShadow(false);
		W->SetMaterial(0, GladAssets::MakeTint(this, FLinearColor(0.22f, 0.01f, 0.01f)));
		W->RegisterComponent();
		W->AttachToComponent(M, FAttachmentTransformRules::KeepWorldTransform, Bone);
		Wounds.Add(W);
		return;
	}
	if (Wounds.Num() >= 8)
	{
		// Re-use the oldest mark.
		UStaticMeshComponent* Old = Wounds[0];
		Wounds.RemoveAt(0);
		if (Old) Old->DestroyComponent();
	}
	// Project the hit point onto the torso box (half extents 13 x 21 x 30, centred 30 up the spine).
	const FVector Centre(0, 0, 30);
	const FVector Local = Spine->GetComponentTransform().InverseTransformPosition(WorldPos) - Centre;
	FVector D = Local.GetSafeNormal();
	if (D.IsNearlyZero()) D = FVector(1, 0, 0);
	const FVector Half(13.5f, 21.5f, 26.f);
	const float T = FMath::Min3(Half.X / FMath::Max(0.001f, FMath::Abs(D.X)), Half.Y / FMath::Max(0.001f, FMath::Abs(D.Y)), Half.Z / FMath::Max(0.001f, FMath::Abs(D.Z)));
	const FVector P = Centre + D * T + FVector(0, 0, FMath::FRandRange(-6.f, 6.f));
	// Flatten along whichever face the point landed on.
	FVector Scale(0.07f, 0.07f, 0.07f);
	const FVector A = (D * T).GetAbs();
	if (A.X >= Half.X - 0.1f) Scale.X = 0.015f;
	else if (A.Y >= Half.Y - 0.1f) Scale.Y = 0.015f;
	else Scale.Z = 0.015f;
	Scale *= FMath::FRandRange(0.7f, 1.3f);
	Scale.Z *= FMath::FRandRange(1.f, 2.f);   // runs downward a little

	UStaticMeshComponent* W = NewObject<UStaticMeshComponent>(this);
	W->SetupAttachment(Spine);
	W->SetStaticMesh(GladAssets::Sphere());
	W->SetRelativeLocation(P);
	W->SetRelativeScale3D(Scale);
	W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	W->SetCastShadow(false);
	W->SetMaterial(0, GladAssets::MakeTint(this, FLinearColor(0.22f, 0.01f, 0.01f)));
	W->SetOwnerNoSee(Torso->bOwnerNoSee);
	W->RegisterComponent();
	Wounds.Add(W);
}

void AGladiatorCharacter::ClearWounds()
{
	for (UStaticMeshComponent* W : Wounds)
	{
		if (W) W->DestroyComponent();
	}
	Wounds.Empty();
}

bool AGladiatorCharacter::TryLightAttack()
{
	if (!bArmed || IsBusy() || Stamina < LightCost * 0.5f) return false;
	Stamina -= LightCost;
	StaminaRegenDelay = 0.8f;
	EnterState(ECombatState::LightAttack, AttackDuration(false));
	return true;
}

bool AGladiatorCharacter::TryHeavyAttack()
{
	if (!bArmed || IsBusy() || Stamina < HeavyCost * 0.5f) return false;
	Stamina -= HeavyCost;
	StaminaRegenDelay = 1.0f;
	EnterState(ECombatState::HeavyAttack, AttackDuration(true));
	return true;
}

void AGladiatorCharacter::SetBlocking(bool bInWantsBlock)
{
	const bool bWasWanting = bWantsBlock;
	bWantsBlock = bInWantsBlock && bArmed;
	if (bWantsBlock && !bWasWanting)
	{
		PrevBlockStartedAt = BlockStartedAt;
		BlockStartedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}
	if (bWantsBlock && State == ECombatState::Idle)
	{
		EnterState(ECombatState::Blocking, 0.f);
	}
	else if (!bWantsBlock && State == ECombatState::Blocking)
	{
		EnterState(ECombatState::Idle, 0.f);
	}
}

bool AGladiatorCharacter::TryDodge(const FVector& WorldDirection)
{
	if (State == ECombatState::Dead || State == ECombatState::Dodging || State == ECombatState::Staggered || State == ECombatState::Working) return false;
	if (Stamina < DodgeCost * 0.5f) return false;
	// Allowed to cancel the recovery of an attack, but not its wind-up.
	if ((State == ECombatState::LightAttack || State == ECombatState::HeavyAttack) && !bHitDone) return false;

	Stamina -= DodgeCost;
	StaminaRegenDelay = 0.8f;
	FVector Dir = WorldDirection.GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = -GetActorForwardVector();
	}
	DodgeDirection = Dir;
	EnterState(ECombatState::Dodging, 0.5f);
	if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this))
	{
		FX->OnDodge(GetActorLocation() - FVector(0, 0, 85));
	}
	LaunchCharacter(Dir * (700.f + Agility * 6.f) + FVector(0, 0, 120.f), true, true);
	return true;
}

void AGladiatorCharacter::StartWorking(float Duration)
{
	if (State == ECombatState::Dead) return;
	EnterState(ECombatState::Working, Duration);
}

void AGladiatorCharacter::Revive(float HealthFraction)
{
	EnterState(ECombatState::Idle, 0.f);
	Health = FMath::Max(1.f, GetMaxHealth() * HealthFraction);
	Stamina = GetMaxStamina();
	DamageTakenThisFight = 0.f;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	PoseBodyRoll = 0.f;
	PoseBodyPitch = 0.f;
	RiposteUntil = -10.0;
	ClearWounds();
}

void AGladiatorCharacter::ReceiveHit(AGladiatorCharacter* Attacker, float Damage, bool bHeavy, bool bCrit)
{
	if (State == ECombatState::Dead || bInvulnerable) return;
	UGladFXSubsystem* FX = UGladFXSubsystem::Get(this);
	const double Now = GetWorld()->GetTimeSeconds();

	// Dodge roll: invulnerable for most of it.
	if (State == ECombatState::Dodging && StateTime < 0.38f) return;

	const FVector ToAttacker = Attacker ? (Attacker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const bool bFacing = FVector::DotProduct(GetActorForwardVector(), ToAttacker) > 0.25f;
	bool bBlocked = false;
	bool bGuardBroken = false;

	// Parry: the guard came up just before the blow landed. Spamming the guard doesn't count.
	if (State == ECombatState::Blocking && bFacing && Attacker && bArmed)
	{
		const bool bFresh = Now - BlockStartedAt <= ParryWindow() && BlockStartedAt - PrevBlockStartedAt > 0.5;
		const bool bSkilled = IsPlayerControlled() || FMath::FRand() < Skill / 160.f;
		if (bFresh && bSkilled)
		{
			Attacker->EnterState(ECombatState::Staggered, bHeavy ? 1.3f : 1.05f);
			Attacker->RiposteUntil = Now + 1.4;
			Attacker->LaunchCharacter(ToAttacker * 260.f, true, false);
			Stamina = FMath::Min(GetMaxStamina(), Stamina + 10.f);
			OnParry.Broadcast(this, Attacker);
			if (FX) FX->OnHit(Attacker, this, EGladHitResult::Parried, 0.f, bHeavy, false, false, !bUsesScutum);
			return;
		}
	}

	// Riposte: a fighter who was just parried takes extra punishment.
	bool bRiposte = false;
	if (IsOpenToRiposte())
	{
		bRiposte = true;
		Damage *= 1.6f;
		RiposteUntil = -10.0;
	}

	if (State == ECombatState::Blocking && bFacing)
	{
		const float ShieldFactor = bHasShield ? (bUsesScutum ? 0.75f : 0.9f) : 1.3f;
		Stamina -= Damage * (bHeavy ? 2.2f : 1.1f) * ShieldFactor;
		StaminaRegenDelay = 0.6f;
		if (Stamina <= 0.f)
		{
			Stamina = 0.f;
			bGuardBroken = true;
			Damage *= 0.6f;
		}
		else
		{
			bBlocked = true;
			Damage *= bHeavy ? 0.3f : 0.08f;
		}
	}

	Damage *= 1.f - GladData::ArmourReduction(ArmourTier);
	Health -= Damage;
	DamageTakenThisFight += Damage;
	HitFlash = bBlocked ? 0.f : 0.18f;

	if (Attacker)
	{
		Attacker->OnHitLanded.Broadcast(Attacker, this, Damage, bBlocked);
		const FVector Push = -ToAttacker * (bBlocked ? 250.f : (bHeavy ? 650.f : 320.f));
		LaunchCharacter(Push, true, false);
	}

	const bool bKilled = Health <= 0.f && !bNonLethal;
	if (FX)
	{
		const EGladHitResult R = bGuardBroken ? EGladHitResult::GuardBroken : (bBlocked ? EGladHitResult::Blocked : EGladHitResult::Hit);
		FX->OnHit(Attacker, this, R, Damage, bHeavy, bCrit || bRiposte, bKilled, !bUsesScutum, bRiposte ? TEXT("Riposte!") : nullptr);
	}

	if (Health <= 0.f)
	{
		if (bNonLethal)
		{
			Health = 1.f;
			EnterState(ECombatState::Staggered, 1.4f);
		}
		else
		{
			Health = 0.f;
			EnterState(ECombatState::Dead, 0.f);
			GetCharacterMovement()->DisableMovement();
		}
		return;
	}

	if (bGuardBroken)
	{
		EnterState(ECombatState::Staggered, 1.0f);
	}
	else if (!bBlocked)
	{
		const bool bHyperArmour = State == ECombatState::HeavyAttack && StateTime > StateDuration * 0.25f;
		if (bHeavy || (!bHyperArmour && FMath::FRand() < 0.45f))
		{
			EnterState(ECombatState::Staggered, bHeavy ? 0.65f : 0.35f);
		}
	}
}

void AGladiatorCharacter::DoHitCheck(bool bHeavy)
{
	const float Reach = (bHeavy ? 215.f : 190.f) + (bUsesTrident ? 60.f : 0.f);
	const float CosCone = FMath::Cos(FMath::DegreesToRadians(bHeavy ? 55.f : 65.f));
	const FVector Me = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();

	float Damage = GladData::WeaponDamage(WeaponTier) * (1.f + Strength / 40.f) * (bHeavy ? 1.9f : 1.f) * FMath::FRandRange(0.9f, 1.1f);
	const bool bCrit = FMath::FRand() < Skill / 220.f;
	if (bCrit)
	{
		Damage *= 1.5f;
	}

	for (TActorIterator<AGladiatorCharacter> It(GetWorld()); It; ++It)
	{
		AGladiatorCharacter* Other = *It;
		if (Other == this || Other->IsDead() || Other->bInvulnerable) continue;
		const FVector To = Other->GetActorLocation() - Me;
		if (FMath::Abs(To.Z) > 120.f) continue;
		const float Dist = To.Size2D();
		if (Dist > Reach + 34.f) continue;
		if (FVector::DotProduct(Fwd, To.GetSafeNormal2D()) < CosCone) continue;
		Other->ReceiveHit(this, Damage, bHeavy, bCrit);
	}

	// Training posts
	for (TActorIterator<AInteractable> It(GetWorld()); It; ++It)
	{
		AInteractable* Post = *It;
		if (Post->Kind != EInteractKind::TrainingDummy) continue;
		const FVector To = Post->GetActorLocation() - Me;
		if (To.Size2D() > Reach + 30.f) continue;
		if (FVector::DotProduct(Fwd, To.GetSafeNormal2D()) < CosCone) continue;
		Post->OnStruck(this, bHeavy);
		if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this))
		{
			FX->OnPalusStruck(Post->GetActorLocation(), To, bHeavy);
		}
		OnHitLanded.Broadcast(this, Post, Damage, false);
	}
}

void AGladiatorCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateCombat(DeltaSeconds);
	UpdatePose(DeltaSeconds);
}

void AGladiatorCharacter::UpdateCombat(float Dt)
{
	if (State == ECombatState::Dead)
	{
		return;
	}

	StateTime += Dt;

	switch (State)
	{
	case ECombatState::LightAttack:
	case ECombatState::HeavyAttack:
	{
		const bool bHeavy = State == ECombatState::HeavyAttack;
		const float ImpactAt = StateDuration * (bHeavy ? 0.55f : 0.45f);
		if (!bSwingSoundDone && StateTime >= ImpactAt - (bHeavy ? 0.2f : 0.12f))
		{
			bSwingSoundDone = true;
			if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this)) FX->OnSwing(this, bHeavy);
		}
		if (!bHitDone && StateTime >= ImpactAt)
		{
			bHitDone = true;
			DoHitCheck(bHeavy);
		}
		// Small step into the cut.
		if (!bHitDone)
		{
			AddMovementInput(GetActorForwardVector(), bHeavy ? 0.35f : 0.25f);
		}
		if (StateTime >= StateDuration)
		{
			EnterState(bWantsBlock ? ECombatState::Blocking : ECombatState::Idle, 0.f);
		}
		break;
	}
	case ECombatState::Dodging:
	case ECombatState::Staggered:
	case ECombatState::Working:
		if (StateTime >= StateDuration)
		{
			EnterState(bWantsBlock ? ECombatState::Blocking : ECombatState::Idle, 0.f);
		}
		break;
	case ECombatState::Idle:
		if (bWantsBlock && bArmed)
		{
			EnterState(ECombatState::Blocking, 0.f);
		}
		break;
	default:
		break;
	}

	// Stamina
	StaminaRegenDelay -= Dt;
	if (StaminaRegenDelay <= 0.f)
	{
		const float Rate = (State == ECombatState::Blocking ? 9.f : 24.f) * (1.f + Constitution / 100.f);
		Stamina = FMath::Min(GetMaxStamina(), Stamina + Rate * Dt);
	}

	// Speed
	float SpeedScale = 1.f;
	if (State == ECombatState::Blocking) SpeedScale = 0.45f;
	else if (State == ECombatState::LightAttack || State == ECombatState::HeavyAttack) SpeedScale = 0.3f;
	else if (State == ECombatState::Staggered || State == ECombatState::Working) SpeedScale = 0.f;
	GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed * GetSpeedMultiplier() * SpeedScale * SpeedBoost;

	if (HitFlash > 0.f)
	{
		HitFlash -= Dt;
	}
}

void AGladiatorCharacter::UpdatePose(float Dt)
{
	if (!Torso) return;

	const float Speed = GetVelocity().Size2D();
	const float MoveAlpha = FMath::Clamp(Speed / 450.f, 0.f, 1.5f);
	WalkPhase += Dt * (4.f + Speed * 0.012f);
	const float Swing = FMath::Sin(WalkPhase);

	// A footstep each time the legs pass each other.
	const float StepSign = FMath::Sign(Swing);
	if (StepSign != LastStepSign && Speed > 80.f && GetCharacterMovement()->IsMovingOnGround() && State != ECombatState::Dodging)
	{
		if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this))
		{
			FX->OnFootstep(GetActorLocation() - FVector(0, 0, 88), FMath::Clamp(Speed / 450.f, 0.4f, 1.3f) * (IsPlayerControlled() ? 1.f : 0.7f));
		}
	}
	LastStepSign = StepSign;
	if (bUseSkeletal) return;   // the anim blueprint and montages pose the body

	FRotator TargetL(0, 0, 0), TargetR(0, 0, 0);
	FRotator TargetHipL(Swing * 32.f * MoveAlpha, 0, 0);
	FRotator TargetHipR(-Swing * 32.f * MoveAlpha, 0, 0);
	FRotator TargetSpine(MoveAlpha * 6.f, 0, 0);
	float TargetRoll = 0.f;
	float TargetBodyPitch = 0.f;
	float Drop = 0.f;
	bool bDirect = false;   // attack arcs are evaluated directly rather than smoothed

	if (bArmed)
	{
		// Guard stance: sword forward, shield across the body.
		TargetR = FRotator(38.f, 14.f, 0.f);
		TargetL = FRotator(52.f, 22.f, 0.f);
		TargetHipL.Pitch = Swing * 24.f * MoveAlpha + 8.f;
		TargetHipR.Pitch = -Swing * 24.f * MoveAlpha - 8.f;
	}
	else
	{
		TargetR = FRotator(-Swing * 26.f * MoveAlpha, 0, 6.f);
		TargetL = FRotator(Swing * 26.f * MoveAlpha, 0, -6.f);
	}

	const float T = StateDuration > 0.f ? FMath::Clamp(StateTime / StateDuration, 0.f, 1.f) : 0.f;

	switch (State)
	{
	case ECombatState::LightAttack:
	{
		// Horizontal cut from right to left.
		bDirect = true;
		const float Wind = 0.45f;
		if (T < Wind)
		{
			const float A = Ease(T / Wind);
			PoseShoulderR = LerpRot(FRotator(38, 14, 0), FRotator(95, 80, 0), A);
			TargetSpine.Yaw = 25.f * A;
		}
		else
		{
			const float A = Ease(FMath::Clamp((T - Wind) / 0.25f, 0.f, 1.f));
			const float B = Ease(FMath::Clamp((T - 0.7f) / 0.3f, 0.f, 1.f));
			PoseShoulderR = LerpRot(LerpRot(FRotator(95, 80, 0), FRotator(85, -55, 0), A), FRotator(38, 14, 0), B);
			TargetSpine.Yaw = FMath::Lerp(25.f, -20.f, A) * (1.f - B);
		}
		break;
	}
	case ECombatState::HeavyAttack:
	{
		// Overhead chop.
		bDirect = true;
		const float Wind = 0.55f;
		if (T < Wind)
		{
			const float A = Ease(T / Wind);
			PoseShoulderR = LerpRot(FRotator(38, 14, 0), FRotator(195, 5, 0), A);
			TargetSpine.Pitch = -10.f * A;
		}
		else
		{
			const float A = Ease(FMath::Clamp((T - Wind) / 0.18f, 0.f, 1.f));
			const float B = Ease(FMath::Clamp((T - 0.75f) / 0.25f, 0.f, 1.f));
			PoseShoulderR = LerpRot(LerpRot(FRotator(195, 5, 0), FRotator(40, -5, 0), A), FRotator(38, 14, 0), B);
			TargetSpine.Pitch = FMath::Lerp(-10.f, 22.f, A) * (1.f - B);
		}
		TargetHipL.Pitch = 25.f;
		TargetHipR.Pitch = -20.f;
		break;
	}
	case ECombatState::Blocking:
		TargetL = FRotator(80.f, 32.f, 0.f);
		TargetR = FRotator(55.f, -5.f, 0.f);
		TargetSpine.Pitch = 8.f;
		Drop = 8.f;
		break;
	case ECombatState::Dodging:
	{
		const float A = FMath::Sin(T * PI);
		Drop = 35.f * A;
		const FVector Local = GetActorTransform().InverseTransformVectorNoScale(DodgeDirection);
		TargetBodyPitch = Local.X * 25.f * A;
		TargetRoll = Local.Y * 25.f * A;
		TargetHipL.Pitch = 50.f * A;
		TargetHipR.Pitch = 50.f * A;
		break;
	}
	case ECombatState::Staggered:
		TargetSpine.Pitch = -18.f;
		TargetL = FRotator(30.f, -30.f, 0.f);
		TargetR = FRotator(30.f, 40.f, 0.f);
		break;
	case ECombatState::Working:
	{
		const float Chop = FMath::Sin(StateTime * 7.f);
		TargetR = FRotator(70.f + Chop * 55.f, 10.f, 0.f);
		TargetL = FRotator(70.f + Chop * 55.f, -10.f, 0.f);
		TargetSpine.Pitch = 15.f + Chop * 10.f;
		Drop = 10.f;
		break;
	}
	case ECombatState::Dead:
		TargetRoll = 88.f;
		TargetL = FRotator(150.f, 0, 0);
		TargetR = FRotator(20.f, 0, 0);
		Drop = -12.f;
		break;
	default:
		break;
	}

	const float Sharp = 14.f;
	if (!bDirect)
	{
		PoseShoulderR = InterpRot(PoseShoulderR, TargetR, Dt, Sharp);
	}
	PoseShoulderL = InterpRot(PoseShoulderL, TargetL, Dt, Sharp);
	PoseHipL = InterpRot(PoseHipL, TargetHipL, Dt, Sharp);
	PoseHipR = InterpRot(PoseHipR, TargetHipR, Dt, Sharp);
	PoseSpine = InterpRot(PoseSpine, TargetSpine, Dt, bDirect ? 20.f : 10.f);
	PoseBodyRoll = FMath::FInterpTo(PoseBodyRoll, TargetRoll, Dt, State == ECombatState::Dead ? 5.f : 12.f);
	PoseBodyPitch = FMath::FInterpTo(PoseBodyPitch, TargetBodyPitch, Dt, 12.f);

	ShoulderL->SetRelativeRotation(PoseShoulderL);
	ShoulderR->SetRelativeRotation(PoseShoulderR);
	HipL->SetRelativeRotation(PoseHipL);
	HipR->SetRelativeRotation(PoseHipR);
	Spine->SetRelativeRotation(PoseSpine);
	// Keep the shield upright whatever the arm is doing.
	HandL->SetRelativeRotation(FRotator(-PoseShoulderL.Pitch, 0.f, 0.f));

	const float Bob = bArmed || State != ECombatState::Idle ? 0.f : FMath::Abs(FMath::Cos(WalkPhase)) * 3.f * MoveAlpha;
	BodyRoot->SetRelativeLocation(FVector(0, 0, -90.f - Drop + Bob));
	BodyRoot->SetRelativeRotation(FRotator(-PoseBodyPitch, 0.f, PoseBodyRoll));

	// Hit flash: briefly redden the skin of the torso.
	if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Torso->GetMaterial(0)))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), HitFlash > 0.f ? FLinearColor(0.9f, 0.05f, 0.03f) : TorsoColour);
	}
}
