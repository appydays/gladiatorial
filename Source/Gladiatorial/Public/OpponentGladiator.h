#pragma once

#include "CoreMinimal.h"
#include "GladiatorCharacter.h"
#include "OpponentGladiator.generated.h"

/**
 * Arena AI. A small state machine: close the distance, circle, strike, react to the
 * player's wind-ups with a block or a dodge. How often it reacts correctly, and how
 * aggressive it is, comes from its Skill and Agility, so later opponents read you better.
 */
UCLASS()
class AOpponentGladiator : public AGladiatorCharacter
{
	GENERATED_BODY()
public:
	AOpponentGladiator();
	virtual void Tick(float DeltaSeconds) override;

	/** Set false to freeze the AI (intro and outro of a bout). */
	bool bActive = false;

protected:
	float ThinkTimer = 0.f;
	float AttackCooldown = 1.5f;
	float CircleDir = 1.f;
	float ReactCooldown = 0.f;
	bool bReactedToThisSwing = false;
};
