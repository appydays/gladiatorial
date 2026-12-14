#pragma once

#include "CoreMinimal.h"
#include "GladiatorTypes.generated.h"

/** The three stages of the career: a country village, a provincial town, then Rome itself. */
UENUM(BlueprintType)
enum class EGLocation : uint8
{
	Village,
	Town,
	Rome
};

/** What an interactable thing in the world does when the player uses it. */
UENUM(BlueprintType)
enum class EInteractKind : uint8
{
	None,
	Dominus,        // the master: hands out chores and pays for them
	TaskPoint,      // a place a chore sends you to
	Bed,            // sleep: ends the day, heals, autosaves
	Medicus,        // doctor: heals injuries for denarii
	Taberna,        // food, wine and dice
	Armourer,       // buy better weapons and armour
	TrainingDummy,  // the palus: hit it to train weapon skill
	LiftingStone,   // train strength
	Doctore,        // the trainer: non-lethal sparring
	ArenaGate,      // enter the next arena bout
	Travel          // move on to the next, bigger arena
};

/** Fighting styles. These change the look, the weapon and some stats. */
UENUM(BlueprintType)
enum class EFighterStyle : uint8
{
	Slave,
	Tiro,
	Murmillo,
	Thraex,
	Retiarius,
	Secutor,
	Hoplomachus,
	Champion
};

/** Everything about the player's life that persists between sessions. */
USTRUCT(BlueprintType)
struct FGladiatorProfile
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite) FString Name = TEXT("Lucius");
	UPROPERTY(BlueprintReadWrite) bool bFemale = false;
	UPROPERTY(BlueprintReadWrite) float AgeYears = 15.f;

	UPROPERTY(BlueprintReadWrite) int32 Denarii = 0;
	UPROPERTY(BlueprintReadWrite) int32 Fama = 0;          // reputation with the crowd

	UPROPERTY(BlueprintReadWrite) float Strength = 8.f;
	UPROPERTY(BlueprintReadWrite) float Constitution = 8.f;
	UPROPERTY(BlueprintReadWrite) float Agility = 10.f;
	UPROPERTY(BlueprintReadWrite) float Skill = 2.f;       // weapon skill (ars gladiatoria)

	UPROPERTY(BlueprintReadWrite) float Health = 96.f;
	UPROPERTY(BlueprintReadWrite) float Energy = 100.f;    // fatigue: work and training use it, sleep restores it
	UPROPERTY(BlueprintReadWrite) float Injury = 0.f;      // 0..100: lowers max health until it heals

	UPROPERTY(BlueprintReadWrite) int32 Day = 1;
	UPROPERTY(BlueprintReadWrite) float Hour = 7.f;
	UPROPERTY(BlueprintReadWrite) EGLocation Location = EGLocation::Village;

	UPROPERTY(BlueprintReadWrite) int32 ArenaRank = 0;     // bouts won at the current location's arena
	UPROPERTY(BlueprintReadWrite) bool bTravelUnlocked = false;
	UPROPERTY(BlueprintReadWrite) bool bChampionDefeated = false;

	UPROPERTY(BlueprintReadWrite) int32 WeaponTier = 0;
	UPROPERTY(BlueprintReadWrite) int32 ArmourTier = 0;

	UPROPERTY(BlueprintReadWrite) int32 FightsWon = 0;
	UPROPERTY(BlueprintReadWrite) int32 FightsLost = 0;
	UPROPERTY(BlueprintReadWrite) int32 SparsWon = 0;
	UPROPERTY(BlueprintReadWrite) int32 TasksDone = 0;

	UPROPERTY(BlueprintReadWrite) FName ActiveTask = NAME_None;
	UPROPERTY(BlueprintReadWrite) int32 ActiveStep = 0;

	float MaxHealth() const { return 80.f + Constitution * 2.f; }
	float EffectiveMaxHealth() const { return MaxHealth() * (1.f - Injury / 150.f); }
	float MaxStamina() const { return 80.f + Constitution * 1.f + Agility * 0.5f; }
	int32 AgeWhole() const { return FMath::FloorToInt(AgeYears); }
};

/** A chore given by the dominus: walk through the steps, get paid, get a little stronger. */
struct FTaskDef
{
	FName Id;
	FString Title;
	TArray<FName> Steps;        // ids of TaskPoint interactables, in order
	TArray<FString> StepText;   // objective text for each step
	int32 Reward = 1;
	float Hours = 1.f;
	float Energy = 10.f;
	float Str = 0.f, Con = 0.f, Agi = 0.f;
	EGLocation Location = EGLocation::Village;
};

/** An arena opponent. */
struct FOpponentDef
{
	FString Name;
	EFighterStyle Style = EFighterStyle::Tiro;
	float Str = 10, Con = 10, Agi = 10, Skill = 5;
	int32 WeaponTier = 0, ArmourTier = 0;
	int32 Prize = 10;
	int32 Fama = 5;
	FLinearColor Colour = FLinearColor::Red;
	FString Taunt;
};

/** Shop item tiers. */
struct FGearDef
{
	FString Name;
	int32 Cost;
};

namespace GladData
{
	const TArray<FTaskDef>& Tasks();
	const FTaskDef* FindTask(FName Id);
	const TArray<FOpponentDef>& Ladder(EGLocation Location);
	const TArray<FGearDef>& Weapons();
	const TArray<FGearDef>& Armours();
	FString LocationName(EGLocation Location);
	FString StyleName(EFighterStyle Style);
	/** Minimum age to fight in this location's arena. */
	int32 MinFightAge(EGLocation Location);
	/** Doctor's fee scales with the size of the town. */
	int32 MedicusFee(EGLocation Location);
	/** Weapon damage per hit for a tier. */
	float WeaponDamage(int32 Tier);
	/** Fraction of damage stopped by armour. */
	float ArmourReduction(int32 Tier);
	/** Stat gains shrink as a stat rises. */
	float Diminish(float Current);

	constexpr float SecondsPerGameHour = 30.f;  // a full waking day (07:00-23:00) lasts about 8 minutes
	constexpr float DaysPerYear = 7.f;          // the character ages a year every in-game week
}
