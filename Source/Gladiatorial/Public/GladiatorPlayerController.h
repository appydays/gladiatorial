#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GladiatorPlayerController.generated.h"

/** Shows the mouse cursor while a menu is open, so options can be clicked. */
UCLASS()
class AGladiatorPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AGladiatorPlayerController();
	virtual void PlayerTick(float DeltaTime) override;

	/** True on phones and tablets, or on desktop with -touchui for testing. */
	bool UsesTouchUI() const;

protected:
	bool bCursorMode = false;
};
