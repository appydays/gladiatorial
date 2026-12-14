#pragma once

#include "CoreMinimal.h"
#include "GladiatorCharacter.h"
#include "InputActionValue.h"
#include "PlayerGladiator.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class AInteractable;
class AGladiatorGameMode;

/** The player: third/first person camera, keyboard/mouse, gamepad and touch input, interaction and lock-on. */
UCLASS()
class APlayerGladiator : public AGladiatorCharacter
{
	GENERATED_BODY()
public:
	APlayerGladiator();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetFirstPerson(bool bFirst);
	bool IsFirstPerson() const { return bFirstPerson; }
	void SetLockTarget(AGladiatorCharacter* Target);
	AGladiatorCharacter* GetLockTarget() const { return LockTarget.Get(); }
	AInteractable* GetFocusInteractable() const { return FocusInteractable.Get(); }

	/** Camera shake: trauma 0..1 decays over time; the shake is trauma squared. */
	void AddTrauma(float Amount) { Trauma = FMath::Min(1.f, Trauma + Amount); }

	/** On-screen touch buttons call these (see GladiatorHUD). */
	void TouchButton(FName Button, bool bPressed);

protected:
	virtual void BeginPlay() override;

	AGladiatorGameMode* GM() const;
	bool InputBlocked() const;
	void BuildInput();

	void OnMove(const FInputActionValue& V);
	void OnLook(const FInputActionValue& V);
	void OnSprintStart();
	void OnSprintStop();
	void OnInteract();
	void OnLight();
	void OnHeavy();
	void OnBlockStart();
	void OnBlockStop();
	void OnDodge();
	void OnLockOn();
	void OnToggleView();
	void OnProfile();
	void OnPause();
	void OnMenuUp();
	void OnMenuDown();
	void OnMenuConfirm();
	void OnOption(int32 Index);
	void OnOption1() { OnOption(0); }
	void OnOption2() { OnOption(1); }
	void OnOption3() { OnOption(2); }
	void OnOption4() { OnOption(3); }
	void OnOption5() { OnOption(4); }
	void OnDebugSkipDays();

	void UpdateFocus();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TMap<FName, TObjectPtr<UInputAction>> Actions;

	TWeakObjectPtr<AInteractable> FocusInteractable;
	TWeakObjectPtr<AGladiatorCharacter> LockTarget;
	bool bFirstPerson = false;
	bool bSprinting = false;
	FVector2D LastMoveInput = FVector2D::ZeroVector;
	float MoveInputAge = 0.f;
	float Trauma = 0.f;
	float ShakeClock = 0.f;
	void UpdateShake();
};
