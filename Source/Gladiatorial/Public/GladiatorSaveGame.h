#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GladiatorTypes.h"
#include "GladiatorGameInstance.h"
#include "GladiatorSaveGame.generated.h"

UCLASS()
class UGladiatorSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() FGladiatorProfile Profile;
	UPROPERTY() FDateTime SavedAt;
};

UCLASS()
class UGladSettingsSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FGladSettings Settings;
};
