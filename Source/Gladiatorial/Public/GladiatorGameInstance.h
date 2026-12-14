#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GladiatorTypes.h"
#include "GladiatorGameInstance.generated.h"

/** Owns the player's profile for the whole session, across location changes, and saves/loads it. */
/** Device settings, saved apart from the story save. */
USTRUCT()
struct FGladSettings
{
	GENERATED_BODY()
	UPROPERTY() float MasterVolume = 0.8f;
	/** Moderate blood (spray, stains, wounds). Off swaps it for dust. */
	UPROPERTY() bool bBlood = true;
	UPROPERTY() bool bCameraShake = true;
	UPROPERTY() bool bHitStop = true;
};

UCLASS()
class UGladiatorGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadWrite) FGladiatorProfile Profile;

	/** True once a game has been started or loaded: a level reload then skips the title screen. */
	UPROPERTY(BlueprintReadOnly) bool bInGame = false;

	/** Development photo tour (-phototour): never touches the real save. */
	bool bNoSave = false;
	int32 TourStage = 0;

	UPROPERTY() FGladSettings Settings;
	void LoadSettings();
	void SaveSettings();
	virtual void Init() override;

	void NewGame(const FString& Name, bool bFemale);
	bool SaveProfile();
	bool LoadProfile();
	bool HasSave() const;
	FString SaveSummary() const;

	static constexpr const TCHAR* SlotName = TEXT("Gladiatorial_Slot0");
	static constexpr const TCHAR* SettingsSlot = TEXT("Gladiatorial_Settings");
};
