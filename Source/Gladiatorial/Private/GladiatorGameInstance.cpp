#include "GladiatorGameInstance.h"
#include "GladiatorSaveGame.h"
#include "Gladiatorial.h"
#include "Kismet/GameplayStatics.h"

void UGladiatorGameInstance::Init()
{
	Super::Init();
	LoadSettings();
}

void UGladiatorGameInstance::LoadSettings()
{
	if (!UGameplayStatics::DoesSaveGameExist(SettingsSlot, 0)) return;
	if (UGladSettingsSave* S = Cast<UGladSettingsSave>(UGameplayStatics::LoadGameFromSlot(SettingsSlot, 0)))
	{
		Settings = S->Settings;
	}
}

void UGladiatorGameInstance::SaveSettings()
{
	if (bNoSave) return;
	UGladSettingsSave* S = Cast<UGladSettingsSave>(UGameplayStatics::CreateSaveGameObject(UGladSettingsSave::StaticClass()));
	S->Settings = Settings;
	UGameplayStatics::SaveGameToSlot(S, SettingsSlot, 0);
}

void UGladiatorGameInstance::NewGame(const FString& Name, bool bFemale)
{
	Profile = FGladiatorProfile();
	Profile.Name = Name;
	Profile.bFemale = bFemale;
	Profile.Health = Profile.EffectiveMaxHealth();
	bInGame = true;
}

bool UGladiatorGameInstance::SaveProfile()
{
	if (bNoSave)
	{
		return true;
	}
	UGladiatorSaveGame* Save = Cast<UGladiatorSaveGame>(UGameplayStatics::CreateSaveGameObject(UGladiatorSaveGame::StaticClass()));
	Save->Profile = Profile;
	Save->SavedAt = FDateTime::Now();
	const bool bOk = UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	UE_LOG(LogGladiatorial, Log, TEXT("Save %s"), bOk ? TEXT("ok") : TEXT("FAILED"));
	return bOk;
}

bool UGladiatorGameInstance::LoadProfile()
{
	if (UGladiatorSaveGame* Save = Cast<UGladiatorSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)))
	{
		Profile = Save->Profile;
		bInGame = true;
		return true;
	}
	return false;
}

bool UGladiatorGameInstance::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

FString UGladiatorGameInstance::SaveSummary() const
{
	if (const UGladiatorSaveGame* Save = Cast<UGladiatorSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)))
	{
		return FString::Printf(TEXT("%s, age %d - day %d in %s - %d denarii"),
			*Save->Profile.Name, Save->Profile.AgeWhole(), Save->Profile.Day,
			*GladData::LocationName(Save->Profile.Location), Save->Profile.Denarii);
	}
	return FString();
}
