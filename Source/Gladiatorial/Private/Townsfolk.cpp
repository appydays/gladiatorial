#include "Townsfolk.h"
#include "GameFramework/CharacterMovementComponent.h"

ATownsfolk::ATownsfolk()
{
	bInvulnerable = true;
}

void ATownsfolk::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	WaitTime = FMath::FRandRange(0.f, 4.f);
	GetCharacterMovement()->MaxWalkSpeed = 160.f;
}

void ATownsfolk::PickGoal()
{
	const FVector2D R = FMath::RandPointInCircle(WanderRadius);
	Goal = Home + FVector(R.X, R.Y, 0.f);
	StuckTime = 0.f;
}

void ATownsfolk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SpeedBoost = 0.4f;

	if (!bWander)
	{
		return;
	}

	if (WaitTime > 0.f)
	{
		WaitTime -= DeltaSeconds;
		if (WaitTime <= 0.f)
		{
			PickGoal();
		}
		return;
	}

	const FVector To = Goal - GetActorLocation();
	if (To.Size2D() < 120.f)
	{
		WaitTime = FMath::FRandRange(2.f, 8.f);
		return;
	}

	AddMovementInput(To.GetSafeNormal2D(), 1.f);
	if (GetVelocity().Size2D() < 30.f)
	{
		StuckTime += DeltaSeconds;
		if (StuckTime > 1.5f)
		{
			PickGoal();
		}
	}
}
