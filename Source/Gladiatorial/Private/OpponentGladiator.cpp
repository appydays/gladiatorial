#include "OpponentGladiator.h"
#include "GladiatorGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"

AOpponentGladiator::AOpponentGladiator()
{
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void AOpponentGladiator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AGladiatorCharacter* Target = FocusTarget.Get();
	const AGladiatorGameMode* GM = GetWorld()->GetAuthGameMode<AGladiatorGameMode>();
	const bool bMenuOpen = GM && GM->GetFlow() != EGameFlow::Playing;
	if (!bActive || bMenuOpen || IsDead() || !Target || Target->IsDead())
	{
		SetBlocking(false);
		return;
	}

	const FVector To = Target->GetActorLocation() - GetActorLocation();
	const float Dist = To.Size2D();
	const FVector Dir = To.GetSafeNormal2D();

	// Always face the opponent (turn rate limited unless mid-swing).
	if (GetCombatState() != ECombatState::Dodging)
	{
		const float TurnSpeed = (GetCombatState() == ECombatState::HeavyAttack || GetCombatState() == ECombatState::LightAttack) ? 2.f : 8.f;
		const FRotator Want = Dir.Rotation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, Want.Yaw, 0), DeltaSeconds, TurnSpeed));
	}

	ReactCooldown -= DeltaSeconds;
	AttackCooldown -= DeltaSeconds;
	ThinkTimer -= DeltaSeconds;

	const float SkillN = FMath::Clamp(Skill / 60.f, 0.f, 1.f);
	const float Reach = 200.f;

	// React to the player's swing once per swing.
	if (Target->IsWindingUp())
	{
		if (!bReactedToThisSwing && Dist < Reach + 90.f && !IsBusy())
		{
			bReactedToThisSwing = true;
			const float Roll = FMath::FRand();
			const float BlockChance = 0.15f + SkillN * 0.65f;
			const float DodgeChance = FMath::Clamp(Agility / 140.f, 0.05f, 0.4f);
			if (Roll < DodgeChance && Stamina > 30.f)
			{
				const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector) * CircleDir;
				TryDodge((Side - Dir * 0.6f).GetSafeNormal());
			}
			else if (Roll < DodgeChance + BlockChance && Stamina > 15.f)
			{
				SetBlocking(true);
				ReactCooldown = 0.9f;
			}
		}
	}
	else
	{
		bReactedToThisSwing = false;
		if (IsBlocking() && ReactCooldown <= 0.f)
		{
			SetBlocking(false);
		}
	}

	if (IsBusy())
	{
		return;
	}

	if (ThinkTimer <= 0.f)
	{
		ThinkTimer = FMath::FRandRange(1.f, 2.5f);
		if (FMath::FRand() < 0.4f) CircleDir = -CircleDir;
	}

	if (Dist > Reach)
	{
		// Close in.
		AddMovementInput(Dir, 1.f);
	}
	else if (Dist < 120.f)
	{
		AddMovementInput(-Dir, 0.6f);
	}
	else
	{
		// Circle while waiting for an opening.
		const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector) * CircleDir;
		AddMovementInput(Side, 0.5f);
	}

	// Punish a staggered or recovering player more readily.
	const bool bOpening = Target->GetCombatState() == ECombatState::Staggered
		|| (!Target->IsWindingUp() && (Target->GetCombatState() == ECombatState::LightAttack || Target->GetCombatState() == ECombatState::HeavyAttack));

	if (Dist < Reach + 15.f && (AttackCooldown <= 0.f || (bOpening && FMath::FRand() < SkillN * 0.08f)) && !IsBlocking())
	{
		const bool bHeavy = FMath::FRand() < (Target->IsBlocking() ? 0.55f : 0.22f);
		if (bHeavy ? TryHeavyAttack() : TryLightAttack())
		{
			const float Aggression = 0.4f + SkillN * 0.6f;
			AttackCooldown = FMath::FRandRange(0.7f, 2.2f) / Aggression;
		}
	}
}
