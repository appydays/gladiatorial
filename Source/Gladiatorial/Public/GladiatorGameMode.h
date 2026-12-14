#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GladiatorTypes.h"
#include "GladiatorGameMode.generated.h"

class AWorldBuilder;
class AInteractable;
class APlayerGladiator;
class AOpponentGladiator;
class AGladiatorCharacter;
class UGladiatorGameInstance;

UENUM()
enum class EGameFlow : uint8
{
	Title,
	Playing,
	Menu,
	Profile
};

UENUM()
enum class EFightPhase : uint8
{
	None,
	Intro,
	Fighting,
	Outro
};

struct FMenuOption
{
	FString Label;
	bool bEnabled = true;
	TFunction<void()> Action;
};

struct FMenu
{
	FString Title;
	FString Body;
	TArray<FMenuOption> Options;
	bool bTitleScreen = false;
	/** Escape / tapping outside closes it. */
	bool bCanCancel = true;
};

struct FGameMessage
{
	FString Text;
	float TimeLeft = 5.f;
	FLinearColor Colour = FLinearColor::White;
};

/**
 * Runs the life of the slave: the clock and the days, chores from the dominus, training,
 * shops, the arena bouts and the move from village to Capua to Rome. The HUD draws what this
 * class exposes, and the player pawn forwards menu input to it.
 */
UCLASS()
class AGladiatorGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AGladiatorGameMode();

	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- State the HUD reads ----
	EGameFlow GetFlow() const { return Flow; }
	EFightPhase GetFightPhase() const { return FightPhase; }
	const FMenu* GetMenu() const { return Flow == EGameFlow::Menu || Flow == EGameFlow::Title ? &Menu : nullptr; }
	int32 GetMenuIndex() const { return MenuIndex; }
	FGladiatorProfile& Profile() const;
	APlayerGladiator* GetPlayer() const;
	AOpponentGladiator* GetOpponent() const { return Opponent; }
	const TArray<FGameMessage>& GetMessages() const { return Messages; }
	FString GetObjectiveText() const;
	AInteractable* GetObjectiveTarget() const;
	FString GetBanner(float& OutAlpha) const;
	bool IsSparring() const { return bSpar; }
	FString NextOpponentSummary() const;

	bool IsMenuOpen() const;
	bool IsPlayerInputBlocked() const;

	// ---- Input from the player ----
	void Interact(AInteractable* Target);
	void ToggleProfile();
	void TogglePause();
	void MenuMove(int32 Delta);
	void MenuConfirm();
	void MenuChoose(int32 Index);
	void DebugSkipDays(int32 Days);

	void Notify(const FString& Text, const FLinearColor& Colour = FLinearColor::White, float Time = 5.f);

protected:
	UGladiatorGameInstance* GI() const;
	void EnsureWorld();

	// Menus and flow
	void OpenMenu(const FMenu& NewMenu);
	void CloseMenu();
	void ShowTitle();
	void ShowSettings(bool bFromTitle);
	void ShowCharacterSelect();
	void StartPlaying(bool bNewGame);
	void ReloadLocation();
	void ShowGameOver(const FString& Why);

	// Time and the body
	void AdvanceTime(float Hours);
	void Sleep(bool bPassedOut, bool bAfterDefeat = false);
	void ApplyProfileToPlayer();
	float Gain(float& Stat, float Base);
	bool SpendEnergy(float Amount, const TCHAR* What);

	// Chores
	void GiveTask();
	void TryAdvanceTask(AInteractable* Point);
	void RefreshMarkers();

	// People and places
	void OpenDominus();
	void OpenTaberna();
	void OpenMedicus();
	void OpenArmourer();
	void OpenDoctore();
	void OpenArenaGate();
	void OpenTravel();
	void UseLiftingStone();

	// Bouts
	void OnPlayerHitSomething(AGladiatorCharacter* Attacker, AActor* Victim, float Damage, bool bBlocked);
	void BeginBout(const FOpponentDef& Def, bool bInSpar);
	void TickBout(float Dt);
	void EndBout(bool bPlayerWon);
	FOpponentDef MakeDoctoreDef() const;

	// Development: -phototour walks through the game taking screenshots into Saved/Tour.
	void TickPhotoTour(float Dt);
	void Shot(const TCHAR* Name);
	void PoseCamera(const FVector& At, float Yaw, float Pitch);
	bool bPhotoTour = false;
	float TourClock = 0.f;
	int32 TourStep = 0;
	TArray<TPair<double, TFunction<void()>>> TourTimers;

	UPROPERTY() TObjectPtr<AWorldBuilder> World;
	UPROPERTY() TObjectPtr<AOpponentGladiator> Opponent;

	EGameFlow Flow = EGameFlow::Title;
	EGameFlow FlowBeforeMenu = EGameFlow::Playing;
	FMenu Menu;
	int32 MenuIndex = 0;
	double MenuClosedAt = -10.0;
	double MenuOpenedAt = -10.0;

	TArray<FGameMessage> Messages;

	EFightPhase FightPhase = EFightPhase::None;
	float FightPhaseTime = 0.f;
	bool bSpar = false;
	bool bPlayerWonBout = false;
	FOpponentDef CurrentFoe;
	FString Banner;
	float BannerTime = 0.f;

	int32 PalusHits = 0;
	bool bWarnedLate = false;
	FName LastTask;
	int32 LastAgeWhole = 0;
	int32 LastDenarii = -1;
	bool bParryTipShown = false;
	int32 SettingsCursor = 0;
};
