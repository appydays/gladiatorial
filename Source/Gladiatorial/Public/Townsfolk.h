#pragma once

#include "CoreMinimal.h"
#include "GladiatorCharacter.h"
#include "Townsfolk.generated.h"

/** Ambient people: stand at a stall, or stroll between random points around a home spot. */
UCLASS()
class ATownsfolk : public AGladiatorCharacter
{
	GENERATED_BODY()
public:
	ATownsfolk();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	bool bWander = true;
	float WanderRadius = 1500.f;
	FVector Home = FVector::ZeroVector;

protected:
	FVector Goal = FVector::ZeroVector;
	float WaitTime = 0.f;
	float StuckTime = 0.f;
	void PickGoal();
};
