#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GladiatorTypes.h"
#include "GladiatorGameInstance.generated.h"

/** Owns the player's profile for the whole session, across location changes, and saves/loads it. */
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

	void NewGame(const FString& Name, bool bFemale);
	bool SaveProfile();
	bool LoadProfile();
	bool HasSave() const;
	FString SaveSummary() const;

	static constexpr const TCHAR* SlotName = TEXT("Gladiatorial_Slot0");
};
