#include "PlayerGladiator.h"
#include "GladiatorGameMode.h"
#include "Interactable.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "EngineUtils.h"
#include "Misc/App.h"

APlayerGladiator::APlayerGladiator()
{
	AutoPossessAI = EAutoPossessAI::Disabled;

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(GetCapsuleComponent());
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 14.f;
	Boom->ProbeSize = 14.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(85.f);

	SetFirstPerson(false);
}

void APlayerGladiator::BeginPlay()
{
	Super::BeginPlay();
	SetFirstPerson(bFirstPerson);
}

AGladiatorGameMode* APlayerGladiator::GM() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<AGladiatorGameMode>() : nullptr;
}

bool APlayerGladiator::InputBlocked() const
{
	const AGladiatorGameMode* G = GM();
	return !G || G->IsPlayerInputBlocked();
}

void APlayerGladiator::SetFirstPerson(bool bFirst)
{
	bFirstPerson = bFirst;
	if (bFirstPerson)
	{
		Boom->SetRelativeLocation(FVector(14, 0, 72));
		Boom->TargetArmLength = 0.f;
		Boom->SocketOffset = FVector::ZeroVector;
		Boom->bDoCollisionTest = false;
		Boom->bEnableCameraLag = false;
		Camera->SetFieldOfView(90.f);
	}
	else
	{
		Boom->SetRelativeLocation(FVector(0, 0, 55));
		Boom->TargetArmLength = 360.f;
		Boom->SocketOffset = FVector(0, 45, 25);
		Boom->bDoCollisionTest = true;
		Boom->bEnableCameraLag = true;
		Camera->SetFieldOfView(85.f);
	}
	SetHeadHiddenForOwner(bFirstPerson);
}

void APlayerGladiator::SetLockTarget(AGladiatorCharacter* Target)
{
	LockTarget = Target;
	GetCharacterMovement()->bOrientRotationToMovement = (Target == nullptr);
}

void APlayerGladiator::BuildInput()
{
	if (Mapping) return;

	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Gladiator"));

	auto Make = [this](const TCHAR* Name, EInputActionValueType Type) {
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		A->bTriggerWhenPaused = true;
		A->bConsumeInput = false;
		if (Type != EInputActionValueType::Boolean)
		{
			A->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
		}
		Actions.Add(Name, A);
		return A;
	};
	auto Map = [this](UInputAction* A, const FKey& Key, bool bSwizzle = false, bool bNegate = false) {
		FEnhancedActionKeyMapping& M = Mapping->MapKey(A, Key);
		if (bSwizzle)
		{
			M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		}
		if (bNegate)
		{
			M.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		}
	};

	UInputAction* Move = Make(TEXT("Move"), EInputActionValueType::Axis2D);
	Map(Move, EKeys::W, true);
	Map(Move, EKeys::S, true, true);
	Map(Move, EKeys::D);
	Map(Move, EKeys::A, false, true);
	Map(Move, EKeys::Up, true);
	Map(Move, EKeys::Down, true, true);
	Map(Move, EKeys::Gamepad_LeftX);
	Map(Move, EKeys::Gamepad_LeftY, true);

	UInputAction* Look = Make(TEXT("Look"), EInputActionValueType::Axis2D);
	Map(Look, EKeys::Mouse2D);
	Map(Look, EKeys::Gamepad_RightX);
	Map(Look, EKeys::Gamepad_RightY, true);

	auto Button = [&](const TCHAR* Name, std::initializer_list<FKey> Keys) {
		UInputAction* A = Make(Name, EInputActionValueType::Boolean);
		for (const FKey& K : Keys) Map(A, K);
	};
	Button(TEXT("Sprint"), { EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick });
	Button(TEXT("Interact"), { EKeys::E, EKeys::Gamepad_FaceButton_Left });
	Button(TEXT("Light"), { EKeys::LeftMouseButton, EKeys::Gamepad_RightShoulder });
	Button(TEXT("Heavy"), { EKeys::F, EKeys::MiddleMouseButton, EKeys::Gamepad_RightTrigger });
	Button(TEXT("Block"), { EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger });
	Button(TEXT("Dodge"), { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Right });
	Button(TEXT("LockOn"), { EKeys::Q, EKeys::Gamepad_RightThumbstick });
	Button(TEXT("ToggleView"), { EKeys::V, EKeys::Gamepad_DPad_Up });
	Button(TEXT("Profile"), { EKeys::Tab, EKeys::C, EKeys::Gamepad_Special_Left });
	Button(TEXT("Pause"), { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right });
	Button(TEXT("MenuUp"), { EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up });
	Button(TEXT("MenuDown"), { EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down });
	Button(TEXT("Confirm"), { EKeys::Enter, EKeys::E, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	Button(TEXT("Option1"), { EKeys::One });
	Button(TEXT("Option2"), { EKeys::Two });
	Button(TEXT("Option3"), { EKeys::Three });
	Button(TEXT("Option4"), { EKeys::Four });
	Button(TEXT("Option5"), { EKeys::Five });
	Button(TEXT("DebugDays"), { EKeys::F9 });
}

void APlayerGladiator::PawnClientRestart()
{
	Super::PawnClientRestart();
	BuildInput();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->ClearAllMappings();
			Sub->AddMappingContext(Mapping, 0);
		}
	}
}

void APlayerGladiator::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();

	UEnhancedInputComponent* EI = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	auto A = [this](const TCHAR* Name) { return Actions.FindRef(Name).Get(); };

	EI->BindAction(A(TEXT("Move")), ETriggerEvent::Triggered, this, &APlayerGladiator::OnMove);
	EI->BindAction(A(TEXT("Look")), ETriggerEvent::Triggered, this, &APlayerGladiator::OnLook);
	EI->BindAction(A(TEXT("Sprint")), ETriggerEvent::Started, this, &APlayerGladiator::OnSprintStart);
	EI->BindAction(A(TEXT("Sprint")), ETriggerEvent::Completed, this, &APlayerGladiator::OnSprintStop);
	EI->BindAction(A(TEXT("Interact")), ETriggerEvent::Started, this, &APlayerGladiator::OnInteract);
	EI->BindAction(A(TEXT("Light")), ETriggerEvent::Started, this, &APlayerGladiator::OnLight);
	EI->BindAction(A(TEXT("Heavy")), ETriggerEvent::Started, this, &APlayerGladiator::OnHeavy);
	EI->BindAction(A(TEXT("Block")), ETriggerEvent::Started, this, &APlayerGladiator::OnBlockStart);
	EI->BindAction(A(TEXT("Block")), ETriggerEvent::Completed, this, &APlayerGladiator::OnBlockStop);
	EI->BindAction(A(TEXT("Dodge")), ETriggerEvent::Started, this, &APlayerGladiator::OnDodge);
	EI->BindAction(A(TEXT("LockOn")), ETriggerEvent::Started, this, &APlayerGladiator::OnLockOn);
	EI->BindAction(A(TEXT("ToggleView")), ETriggerEvent::Started, this, &APlayerGladiator::OnToggleView);
	EI->BindAction(A(TEXT("Profile")), ETriggerEvent::Started, this, &APlayerGladiator::OnProfile);
	EI->BindAction(A(TEXT("Pause")), ETriggerEvent::Started, this, &APlayerGladiator::OnPause);
	EI->BindAction(A(TEXT("MenuUp")), ETriggerEvent::Started, this, &APlayerGladiator::OnMenuUp);
	EI->BindAction(A(TEXT("MenuDown")), ETriggerEvent::Started, this, &APlayerGladiator::OnMenuDown);
	EI->BindAction(A(TEXT("Confirm")), ETriggerEvent::Started, this, &APlayerGladiator::OnMenuConfirm);
	EI->BindAction(A(TEXT("Option1")), ETriggerEvent::Started, this, &APlayerGladiator::OnOption1);
	EI->BindAction(A(TEXT("Option2")), ETriggerEvent::Started, this, &APlayerGladiator::OnOption2);
	EI->BindAction(A(TEXT("Option3")), ETriggerEvent::Started, this, &APlayerGladiator::OnOption3);
	EI->BindAction(A(TEXT("Option4")), ETriggerEvent::Started, this, &APlayerGladiator::OnOption4);
	EI->BindAction(A(TEXT("Option5")), ETriggerEvent::Started, this, &APlayerGladiator::OnOption5);
	EI->BindAction(A(TEXT("DebugDays")), ETriggerEvent::Started, this, &APlayerGladiator::OnDebugSkipDays);
}

void APlayerGladiator::OnMove(const FInputActionValue& V)
{
	const FVector2D In = V.Get<FVector2D>();
	LastMoveInput = In;
	MoveInputAge = 0.f;
	if (InputBlocked() || !Controller) return;

	const FRotator Yaw(0, Controller->GetControlRotation().Yaw, 0);
	const FVector Fwd = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	AddMovementInput(Fwd, In.Y);
	AddMovementInput(Right, In.X);
}

void APlayerGladiator::OnLook(const FInputActionValue& V)
{
	const AGladiatorGameMode* G = GM();
	if (G && G->IsMenuOpen()) return;
	const FVector2D In = V.Get<FVector2D>();
	AddControllerYawInput(In.X);
	AddControllerPitchInput(-In.Y);
}

void APlayerGladiator::OnSprintStart() { bSprinting = true; }
void APlayerGladiator::OnSprintStop() { bSprinting = false; }

void APlayerGladiator::OnInteract()
{
	AGladiatorGameMode* G = GM();
	if (!G || G->IsMenuOpen() || InputBlocked()) return;
	if (AInteractable* I = FocusInteractable.Get())
	{
		G->Interact(I);
	}
}

void APlayerGladiator::OnLight()
{
	if (InputBlocked()) return;
	TryLightAttack();
}

void APlayerGladiator::OnHeavy()
{
	if (InputBlocked()) return;
	TryHeavyAttack();
}

void APlayerGladiator::OnBlockStart()
{
	if (InputBlocked()) return;
	SetBlocking(true);
}

void APlayerGladiator::OnBlockStop()
{
	SetBlocking(false);
}

void APlayerGladiator::OnDodge()
{
	if (InputBlocked() || !Controller) return;
	FVector Dir = FVector::ZeroVector;
	if (MoveInputAge < 0.2f && !LastMoveInput.IsNearlyZero())
	{
		const FRotator Yaw(0, Controller->GetControlRotation().Yaw, 0);
		Dir = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X) * LastMoveInput.Y + FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y) * LastMoveInput.X;
	}
	TryDodge(Dir);
}

void APlayerGladiator::OnLockOn()
{
	if (InputBlocked()) return;
	if (LockTarget.IsValid())
	{
		SetLockTarget(nullptr);
		return;
	}
	AGladiatorCharacter* Best = nullptr;
	float BestD = 1500.f;
	for (TActorIterator<AGladiatorCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->IsDead() || It->bInvulnerable) continue;
		const float D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (D < BestD) { BestD = D; Best = *It; }
	}
	SetLockTarget(Best);
}

void APlayerGladiator::OnToggleView()
{
	const AGladiatorGameMode* G = GM();
	if (G && G->IsMenuOpen()) return;
	SetFirstPerson(!bFirstPerson);
}

void APlayerGladiator::OnProfile()
{
	if (AGladiatorGameMode* G = GM()) G->ToggleProfile();
}

void APlayerGladiator::OnPause()
{
	if (AGladiatorGameMode* G = GM()) G->TogglePause();
}

void APlayerGladiator::OnMenuUp()
{
	if (AGladiatorGameMode* G = GM()) G->MenuMove(-1);
}

void APlayerGladiator::OnMenuDown()
{
	if (AGladiatorGameMode* G = GM()) G->MenuMove(1);
}

void APlayerGladiator::OnMenuConfirm()
{
	if (AGladiatorGameMode* G = GM()) G->MenuConfirm();
}

void APlayerGladiator::OnOption(int32 Index)
{
	if (AGladiatorGameMode* G = GM()) G->MenuChoose(Index);
}

void APlayerGladiator::OnDebugSkipDays()
{
#if !UE_BUILD_SHIPPING
	if (AGladiatorGameMode* G = GM()) G->DebugSkipDays(7);
#endif
}

void APlayerGladiator::TouchButton(FName Button, bool bPressed)
{
	if (Button == TEXT("Block"))
	{
		bPressed ? OnBlockStart() : OnBlockStop();
		return;
	}
	if (Button == TEXT("Sprint"))
	{
		bSprinting = bPressed;
		return;
	}
	if (!bPressed) return;
	if (Button == TEXT("Attack")) OnLight();
	else if (Button == TEXT("Heavy")) OnHeavy();
	else if (Button == TEXT("Dodge")) OnDodge();
	else if (Button == TEXT("Use")) OnInteract();
	else if (Button == TEXT("Lock")) OnLockOn();
	else if (Button == TEXT("View")) OnToggleView();
	else if (Button == TEXT("Profile")) OnProfile();
	else if (Button == TEXT("Menu")) OnPause();
}

void APlayerGladiator::UpdateFocus()
{
	AInteractable* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	const FVector Me = GetActorLocation();
	for (TActorIterator<AInteractable> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist2D(It->GetActorLocation(), Me);
		if (D > It->Radius) continue;
		if (D < BestScore) { BestScore = D; Best = *It; }
	}
	FocusInteractable = Best;
}

void APlayerGladiator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MoveInputAge += DeltaSeconds;

	const bool bCanSprint = bSprinting && !bArmed && Stamina > 1.f;
	SpeedBoost = bCanSprint ? 1.55f : (bArmed ? 0.9f : 1.f);
	if (bCanSprint && GetVelocity().Size2D() > 50.f)
	{
		Stamina = FMath::Max(0.f, Stamina - 6.f * DeltaSeconds);
		StaminaRegenDelay = 0.5f;
	}

	UpdateFocus();
	UpdateShake();

	if (AGladiatorCharacter* Target = LockTarget.Get())
	{
		if (Target->IsDead() || FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > 2500.f)
		{
			SetLockTarget(nullptr);
		}
		else
		{
			const FVector To = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (GetCombatState() != ECombatState::Dodging && !IsDead())
			{
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, To.Rotation().Yaw, 0), DeltaSeconds, 10.f));
			}
			if (Controller)
			{
				const FRotator Cur = Controller->GetControlRotation();
				const FRotator Want(bFirstPerson ? -5.f : -15.f, To.Rotation().Yaw, 0.f);
				Controller->SetControlRotation(FMath::RInterpTo(Cur, Want, DeltaSeconds, 5.f));
			}
		}
	}
}

void APlayerGladiator::UpdateShake()
{
	// Real time, so the shake keeps going through hit-stop.
	const float RealDt = FApp::GetDeltaTime();
	ShakeClock += RealDt;
	Trauma = FMath::Max(0.f, Trauma - 1.5f * RealDt);
	const float S = Trauma * Trauma;
	if (S <= 0.0001f)
	{
		Camera->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		return;
	}
	const float T = ShakeClock * 22.f;
	const float Scale = bFirstPerson ? 0.6f : 1.f;
	Camera->SetRelativeRotation(FRotator(
		FMath::PerlinNoise1D(T + 11.f) * 5.f * S * Scale,
		FMath::PerlinNoise1D(T + 37.f) * 5.f * S * Scale,
		FMath::PerlinNoise1D(T + 73.f) * 4.f * S * Scale));
	Camera->SetRelativeLocation(FVector(0.f,
		FMath::PerlinNoise1D(T + 101.f) * 8.f * S * Scale,
		FMath::PerlinNoise1D(T + 151.f) * 8.f * S * Scale));
}
