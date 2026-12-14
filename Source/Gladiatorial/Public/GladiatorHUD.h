#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GladiatorHUD.generated.h"

class AGladiatorGameMode;
class APlayerGladiator;

/**
 * All UI, drawn straight onto the canvas: status bars, the objective marker, the fight HUD,
 * menus, the character profile, and on phones and tablets the touch buttons.
 * Menus respond to keyboard, gamepad, mouse clicks and taps.
 */
UCLASS()
class AGladiatorHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;

protected:
	struct FButton
	{
		FBox2D Rect;
		FName Id;
		int32 MenuIndex = INDEX_NONE;
	};

	float S = 1.f; // UI scale relative to 1080p
	TArray<FButton> Buttons;

	// Drawing helpers
	void Panel(float X, float Y, float W, float H, const FLinearColor& C);
	void Text(const FString& Str, float X, float Y, const FLinearColor& C, float Size = 1.f, bool bCenter = false, bool bLarge = false);
	float TextWidth(const FString& Str, float Size, bool bLarge = false);
	void Bar(float X, float Y, float W, float H, float Frac, const FLinearColor& C, const FString& Label);
	TArray<FString> Wrap(const FString& Str, float Width, float Size);

	void DrawStatus(AGladiatorGameMode* GM, APlayerGladiator* P);
	void DrawObjective(AGladiatorGameMode* GM, APlayerGladiator* P);
	void DrawFight(AGladiatorGameMode* GM, APlayerGladiator* P);
	void DrawMessages(AGladiatorGameMode* GM);
	void DrawFloatTexts();
	void DrawMenu(AGladiatorGameMode* GM);
	void DrawProfile(AGladiatorGameMode* GM);
	void DrawTouchControls(AGladiatorGameMode* GM, APlayerGladiator* P);
	void TouchButton(FName Id, const FString& Label, float CX, float CY, float Size, bool bHeld);

	void HandlePointer(AGladiatorGameMode* GM, APlayerGladiator* P);
	const FButton* HitTest(const FVector2D& Pos) const;

	// Touch tracking
	bool bWasDown[10] = {};
	FName HeldButton[10];
	FVector2D LastTouch[10];
	bool bLookDrag[10] = {};
	bool bMouseWasDown = false;
};
