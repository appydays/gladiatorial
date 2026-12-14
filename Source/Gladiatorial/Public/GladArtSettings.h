#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GladArtSettings.generated.h"

class USkeletalMesh;
class UAnimInstance;
class UAnimMontage;
class USoundBase;

/**
 * Where real art plugs in. Project Settings > Game > Gladiatorial Art.
 *
 * Every slot is optional. Anything left empty keeps the code-built placeholder, so Fab kits
 * can be brought in one piece at a time (for example the hero first, then the sounds).
 * See Docs/ArtPipeline.md for the recommended assets and the import steps.
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Gladiatorial Art"))
class UGladArtSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UGladArtSettings();
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UGladArtSettings* Get() { return GetDefault<UGladArtSettings>(); }

	// ---- Characters ----
	/** The player, male. A MetaHuman or any humanoid on the UE5 Mannequin skeleton. */
	UPROPERTY(config, EditAnywhere, Category = "Characters") TSoftObjectPtr<USkeletalMesh> HeroMaleMesh;
	UPROPERTY(config, EditAnywhere, Category = "Characters") TSoftObjectPtr<USkeletalMesh> HeroFemaleMesh;
	/** Arena opponents and the doctore (falls back to HeroMaleMesh). */
	UPROPERTY(config, EditAnywhere, Category = "Characters") TSoftObjectPtr<USkeletalMesh> GladiatorMesh;
	/** Villagers and townsfolk (falls back to the placeholder people). */
	UPROPERTY(config, EditAnywhere, Category = "Characters") TSoftObjectPtr<USkeletalMesh> TownsfolkMesh;

	/** Locomotion anim blueprint (idle / walk / run / strafe), e.g. from the Game Animation Sample. */
	UPROPERTY(config, EditAnywhere, Category = "Characters") TSoftClassPtr<UAnimInstance> AnimClass;

	/** Places the mesh in the capsule. The UE5 Mannequin wants (0,0,-90) and yaw -90. */
	UPROPERTY(config, EditAnywhere, Category = "Characters") FVector MeshOffset = FVector(0, 0, -90);
	UPROPERTY(config, EditAnywhere, Category = "Characters") FRotator MeshRotation = FRotator(0, -90, 0);

	/** Sockets (or bones) that hold the weapon and the shield. */
	UPROPERTY(config, EditAnywhere, Category = "Characters") FName WeaponSocket = TEXT("hand_r");
	UPROPERTY(config, EditAnywhere, Category = "Characters") FName ShieldSocket = TEXT("hand_l");

	// ---- Combat montages ----
	// Each is stretched to the gameplay timing in GladiatorCharacter (wind-up, impact, recovery),
	// so the combat balance does not change when the art does.
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> LightAttackMontage;
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> HeavyAttackMontage;
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> BlockMontage;
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> DodgeMontage;
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> HitReactMontage;
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> DeathMontage;
	UPROPERTY(config, EditAnywhere, Category = "Combat Animation") TSoftObjectPtr<UAnimMontage> WorkMontage;

	// ---- Sound ----
	/**
	 * Recorded sounds that replace the synthesized ones. Keys: SwingLight, SwingHeavy, HitFlesh,
	 * HitHeavy, BlockWood, BlockMetal, Parry, Footstep, BodyFall, Roar, Coin, Click, PalusThock.
	 * Use a Sound Cue or MetaSound with random variations for the best result.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Sound") TMap<FName, TSoftObjectPtr<USoundBase>> SoundOverrides;

	/** Ambience loops replacing the synthesized ones. Keys: Crowd, DayCountry, Night. */
	UPROPERTY(config, EditAnywhere, Category = "Sound") TMap<FName, TSoftObjectPtr<USoundBase>> LoopOverrides;
};
