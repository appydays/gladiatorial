#include "GladiatorPlayerController.h"
#include "GladiatorGameMode.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AGladiatorPlayerController::AGladiatorPlayerController()
{
	bShowMouseCursor = false;
}

bool AGladiatorPlayerController::UsesTouchUI() const
{
#if PLATFORM_IOS || PLATFORM_ANDROID
	return true;
#else
	static const bool bForced = FParse::Param(FCommandLine::Get(), TEXT("touchui"));
	return bForced;
#endif
}

void AGladiatorPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	const AGladiatorGameMode* GM = GetWorld()->GetAuthGameMode<AGladiatorGameMode>();
	const bool bWantCursor = !UsesTouchUI() && GM && (GM->GetFlow() == EGameFlow::Menu || GM->GetFlow() == EGameFlow::Title || GM->GetFlow() == EGameFlow::Profile);
	if (bWantCursor != bCursorMode)
	{
		bCursorMode = bWantCursor;
		bShowMouseCursor = bWantCursor;
		if (bWantCursor)
		{
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			SetInputMode(Mode);
		}
		else
		{
			SetInputMode(FInputModeGameOnly());
		}
	}
}
