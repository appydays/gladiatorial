#include "GladiatorGameMode.h"
#include "GladiatorGameInstance.h"
#include "GladiatorHUD.h"
#include "GladiatorPlayerController.h"
#include "PlayerGladiator.h"
#include "OpponentGladiator.h"
#include "Interactable.h"
#include "WorldBuilder.h"
#include "GladAssets.h"
#include "GladFX.h"
#include "Gladiatorial.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	const FLinearColor Gold(1.f, 0.8f, 0.3f);
	const FLinearColor Good(0.5f, 1.f, 0.5f);
	const FLinearColor Bad(1.f, 0.4f, 0.35f);

	FString StatLine(const TCHAR* Name, float Delta)
	{
		return FString::Printf(TEXT("%s +%.1f"), Name, Delta);
	}

	int32 PriceScale(EGLocation L)
	{
		return L == EGLocation::Rome ? 3 : (L == EGLocation::Town ? 2 : 1);
	}
}

AGladiatorGameMode::AGladiatorGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = APlayerGladiator::StaticClass();
	HUDClass = AGladiatorHUD::StaticClass();
	PlayerControllerClass = AGladiatorPlayerController::StaticClass();
}

UGladiatorGameInstance* AGladiatorGameMode::GI() const
{
	return Cast<UGladiatorGameInstance>(GetGameInstance());
}

FGladiatorProfile& AGladiatorGameMode::Profile() const
{
	return GI()->Profile;
}

APlayerGladiator* AGladiatorGameMode::GetPlayer() const
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC ? Cast<APlayerGladiator>(PC->GetPawn()) : nullptr;
}

void AGladiatorGameMode::EnsureWorld()
{
	if (World) return;
	FActorSpawnParameters P;
	World = GetWorld()->SpawnActor<AWorldBuilder>(AWorldBuilder::StaticClass(), FTransform::Identity, P);
	const EGLocation Loc = GI() && GI()->bInGame ? Profile().Location : EGLocation::Village;
	World->Build(Loc);
	World->SetTimeOfDay(GI() && GI()->bInGame ? Profile().Hour : 17.5f);
}

AActor* AGladiatorGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	EnsureWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), World->PlayerSpawn, P);
}

void AGladiatorGameMode::BeginPlay()
{
	Super::BeginPlay();
	EnsureWorld();

#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("phototour")))
	{
		bPhotoTour = true;
		GI()->bNoSave = true;
	}
#endif

	if (GI()->bInGame)
	{
		StartPlaying(false);
	}
	else
	{
		ShowTitle();
	}
}

// ---------------------------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------------------------

bool AGladiatorGameMode::IsMenuOpen() const
{
	if (Flow == EGameFlow::Menu || Flow == EGameFlow::Title || Flow == EGameFlow::Profile) return true;
	// A short grace period stops the key that closed a menu from also acting in the world.
	return FPlatformTime::Seconds() - MenuClosedAt < 0.25;
}

bool AGladiatorGameMode::IsPlayerInputBlocked() const
{
	if (IsMenuOpen()) return true;
	return FightPhase == EFightPhase::Intro || FightPhase == EFightPhase::Outro;
}

void AGladiatorGameMode::OpenMenu(const FMenu& NewMenu)
{
	if (Flow != EGameFlow::Menu && Flow != EGameFlow::Title)
	{
		FlowBeforeMenu = Flow == EGameFlow::Profile ? EGameFlow::Playing : Flow;
	}
	Menu = NewMenu;
	MenuIndex = 0;
	MenuOpenedAt = FPlatformTime::Seconds();
	while (Menu.Options.IsValidIndex(MenuIndex) && !Menu.Options[MenuIndex].bEnabled) ++MenuIndex;
	Flow = Menu.bTitleScreen ? EGameFlow::Title : EGameFlow::Menu;
	if (APlayerGladiator* P = GetPlayer())
	{
		P->SetBlocking(false);
	}
}

void AGladiatorGameMode::CloseMenu()
{
	Flow = EGameFlow::Playing;
	MenuClosedAt = FPlatformTime::Seconds();
}

void AGladiatorGameMode::MenuMove(int32 Delta)
{
	if (Flow != EGameFlow::Menu && Flow != EGameFlow::Title) return;
	const int32 N = Menu.Options.Num();
	if (N == 0) return;
	for (int32 i = 0; i < N; ++i)
	{
		MenuIndex = (MenuIndex + Delta + N) % N;
		if (Menu.Options[MenuIndex].bEnabled) break;
	}
	if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this)) FX->PlayUISound(EGladSound::Click, 0.6f);
}

void AGladiatorGameMode::MenuConfirm()
{
	if (Flow == EGameFlow::Profile)
	{
		ToggleProfile();
		return;
	}
	if (Flow != EGameFlow::Menu && Flow != EGameFlow::Title) return;
	MenuChoose(MenuIndex);
}

void AGladiatorGameMode::MenuChoose(int32 Index)
{
	if (Flow != EGameFlow::Menu && Flow != EGameFlow::Title) return;
	// The key that opened a menu (E is both "use" and "confirm") must not also pick an option.
	if (FPlatformTime::Seconds() - MenuOpenedAt < 0.2) return;
	if (!Menu.Options.IsValidIndex(Index) || !Menu.Options[Index].bEnabled) return;
	// Copy the action out: it may open another menu and replace this one.
	TFunction<void()> Action = Menu.Options[Index].Action;
	if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this)) FX->PlayUISound(EGladSound::Click);
	CloseMenu();
	if (Action)
	{
		Action();
	}
}

void AGladiatorGameMode::ToggleProfile()
{
	if (Flow == EGameFlow::Playing && FightPhase == EFightPhase::None)
	{
		Flow = EGameFlow::Profile;
	}
	else if (Flow == EGameFlow::Profile)
	{
		CloseMenu();
	}
}

void AGladiatorGameMode::TogglePause()
{
	if (Flow == EGameFlow::Title) return;
	if (Flow == EGameFlow::Profile)
	{
		CloseMenu();
		return;
	}
	if (Flow == EGameFlow::Menu)
	{
		if (Menu.bCanCancel) CloseMenu();
		return;
	}

	FMenu M;
	M.Title = TEXT("Paused");
	M.Body = FString::Printf(TEXT("Day %d, %s"), Profile().Day, *GladData::LocationName(Profile().Location));
	M.Options.Add({ TEXT("Resume"), true, [] {} });
	M.Options.Add({ TEXT("Character profile"), FightPhase == EFightPhase::None, [this] { Flow = EGameFlow::Profile; } });
	M.Options.Add({ TEXT("Settings"), true, [this] { ShowSettings(false); } });
	M.Options.Add({ TEXT("Save game"), FightPhase == EFightPhase::None, [this] {
		Notify(GI()->SaveProfile() ? TEXT("Game saved.") : TEXT("Saving failed!"), Gold);
	} });
	M.Options.Add({ TEXT("Save and return to title"), FightPhase == EFightPhase::None, [this] {
		GI()->SaveProfile();
		GI()->bInGame = false;
		ReloadLocation();
	} });
#if !PLATFORM_IOS
	M.Options.Add({ TEXT("Quit game"), true, [this] {
		if (FightPhase == EFightPhase::None) GI()->SaveProfile();
		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
	} });
#endif
	OpenMenu(M);
}

void AGladiatorGameMode::ShowSettings(bool bFromTitle)
{
	FGladSettings& S = GI()->Settings;
	FMenu M;
	M.bTitleScreen = bFromTitle;
	M.Title = TEXT("Settings");
	M.Body = TEXT("Blood is moderate by default. Turning it off replaces it with dust and leaves the bodies clean.");
	auto Reopen = [this, bFromTitle] { GI()->SaveSettings(); ShowSettings(bFromTitle); MenuIndex = SettingsCursor; };
	M.Options.Add({ FString::Printf(TEXT("Volume: %d%%"), FMath::RoundToInt(S.MasterVolume * 100.f)), true, [this, Reopen] {
		SettingsCursor = 0;
		float& V = GI()->Settings.MasterVolume;
		V = V > 0.95f ? 0.f : FMath::Min(1.f, FMath::RoundToFloat(V * 4.f + 1.f) / 4.f);
		Reopen();
	} });
	M.Options.Add({ FString::Printf(TEXT("Blood: %s"), S.bBlood ? TEXT("Moderate") : TEXT("Off")), true, [this, Reopen] {
		SettingsCursor = 1;
		GI()->Settings.bBlood = !GI()->Settings.bBlood;
		if (!GI()->Settings.bBlood)
		{
			if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this)) FX->ClearStains();
			for (TActorIterator<AGladiatorCharacter> It(GetWorld()); It; ++It) It->ClearWounds();
		}
		Reopen();
	} });
	M.Options.Add({ FString::Printf(TEXT("Camera shake: %s"), S.bCameraShake ? TEXT("On") : TEXT("Off")), true, [this, Reopen] {
		SettingsCursor = 2;
		GI()->Settings.bCameraShake = !GI()->Settings.bCameraShake;
		Reopen();
	} });
	M.Options.Add({ FString::Printf(TEXT("Hit-stop (impact freeze): %s"), S.bHitStop ? TEXT("On") : TEXT("Off")), true, [this, Reopen] {
		SettingsCursor = 3;
		GI()->Settings.bHitStop = !GI()->Settings.bHitStop;
		Reopen();
	} });
	M.Options.Add({ TEXT("Back"), true, [this, bFromTitle] { if (bFromTitle) ShowTitle(); else TogglePause(); } });
	OpenMenu(M);
}

void AGladiatorGameMode::ShowTitle()
{
	FMenu M;
	M.bTitleScreen = true;
	M.bCanCancel = false;
	M.Title = TEXT("GLADIATORIAL");
	M.Body = TEXT("From the villa's slave quarters to the sands of the Colosseum");
	const bool bHasSave = GI()->HasSave();
	if (bHasSave)
	{
		M.Options.Add({ FString::Printf(TEXT("Continue  (%s)"), *GI()->SaveSummary()), true, [this] {
			if (GI()->LoadProfile())
			{
				if (Profile().Location != World->Location)
				{
					ReloadLocation();
				}
				else
				{
					StartPlaying(false);
				}
			}
		} });
	}
	M.Options.Add({ TEXT("New life"), true, [this] { ShowCharacterSelect(); } });
	M.Options.Add({ TEXT("Settings"), true, [this] { ShowSettings(true); } });
#if !PLATFORM_IOS
	M.Options.Add({ TEXT("Quit"), true, [this] {
		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
	} });
#endif
	OpenMenu(M);
}

void AGladiatorGameMode::ShowCharacterSelect()
{
	FMenu M;
	M.bTitleScreen = true;
	M.bCanCancel = false;
	M.Title = TEXT("Who are you?");
	M.Body = GI()->HasSave() ? TEXT("Starting a new life replaces your saved game.") : TEXT("Choose your slave.");
	M.Options.Add({ TEXT("Lucius, a slave boy of fifteen"), true, [this] { GI()->NewGame(TEXT("Lucius"), false); StartPlaying(true); } });
	M.Options.Add({ TEXT("Livia, a slave girl of fifteen"), true, [this] { GI()->NewGame(TEXT("Livia"), true); StartPlaying(true); } });
	M.Options.Add({ TEXT("Back"), true, [this] { ShowTitle(); } });
	OpenMenu(M);
}

void AGladiatorGameMode::StartPlaying(bool bNewGame)
{
	FGladiatorProfile& P = Profile();
	LastAgeWhole = P.AgeWhole();
	// A chore only makes sense in the town where it was given.
	if (const FTaskDef* T = GladData::FindTask(P.ActiveTask))
	{
		if (T->Location != P.Location) P.ActiveTask = NAME_None;
	}
	ApplyProfileToPlayer();

	if (APlayerGladiator* Pl = GetPlayer())
	{
		Pl->SetActorLocation(World->BedSpot);
		Pl->SetActorRotation(FRotator::ZeroRotator);
		if (AController* C = Pl->GetController()) C->SetControlRotation(FRotator(-10, 0, 0));
		Pl->OnHitLanded.RemoveAll(this);
		Pl->OnHitLanded.AddUObject(this, &AGladiatorGameMode::OnPlayerHitSomething);
	}

	World->SetTimeOfDay(P.Hour);
	RefreshMarkers();
	Flow = EGameFlow::Playing;

	if (bNewGame)
	{
		FMenu M;
		M.Title = TEXT("Campania, AD 107");
		M.Body = FString::Printf(TEXT("Emperor Trajan has promised Rome games such as the world has never seen.\n\n"
			"You are %s, fifteen years old, born a slave in the villa of Gaius Valerius Felix. You fetch water, "
			"carry the children to school and sweat in the fields. You keep any coins your master tosses you.\n\n"
			"Beyond the farm lies a ludus, where the Doctore trains fighters for the village games. Train hard, "
			"grow strong, and one day you might fight on the sand of the Colosseum itself.\n\n"
			"Speak to the Dominus to get work. Sleep in your bed each night. Stay alive."), *P.Name);
		M.Options.Add({ TEXT("Begin"), true, [this] { GI()->SaveProfile(); } });
		OpenMenu(M);
	}
	else
	{
		Notify(FString::Printf(TEXT("Day %d in %s"), P.Day, *GladData::LocationName(P.Location)), Gold);
	}
}

void AGladiatorGameMode::ReloadLocation()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")));
}

void AGladiatorGameMode::ShowGameOver(const FString& Why)
{
	FMenu M;
	M.Title = TEXT("Mors");
	M.Body = Why;
	M.bCanCancel = false;
	M.Options.Add({ TEXT("Return to your last save"), GI()->HasSave(), [this] {
		GI()->LoadProfile();
		ReloadLocation();
	} });
	M.Options.Add({ TEXT("Title screen"), true, [this] { GI()->bInGame = false; ReloadLocation(); } });
	OpenMenu(M);
}

void AGladiatorGameMode::Notify(const FString& Text, const FLinearColor& Colour, float Time)
{
	Messages.Add({ Text, Time, Colour });
	if (Messages.Num() > 6)
	{
		Messages.RemoveAt(0);
	}
	UE_LOG(LogGladiatorial, Log, TEXT("%s"), *Text);
}

FString AGladiatorGameMode::GetBanner(float& OutAlpha) const
{
	OutAlpha = FMath::Clamp(BannerTime, 0.f, 1.f);
	return BannerTime > 0.f ? Banner : FString();
}

// ---------------------------------------------------------------------------------------------
// Time, body and stats
// ---------------------------------------------------------------------------------------------

void AGladiatorGameMode::ApplyProfileToPlayer()
{
	APlayerGladiator* Pl = GetPlayer();
	if (!Pl) return;
	const FGladiatorProfile& P = Profile();
	const float SavedHealth = P.Health;
	Pl->DisplayName = P.Name;
	Pl->InitStats(P.Strength, P.Constitution, P.Agility, P.Skill, P.WeaponTier, P.ArmourTier, P.Injury / 150.f);
	Pl->Health = FMath::Clamp(SavedHealth, 1.f, Pl->GetMaxHealth());
	Pl->BuildLook(EFighterStyle::Slave, P.bFemale ? FLinearColor(0.6f, 0.55f, 0.45f) : GladColours::Tunic, P.bFemale);
}

float AGladiatorGameMode::Gain(float& Stat, float Base)
{
	const float D = Base * GladData::Diminish(Stat);
	Stat += D;
	return D;
}

bool AGladiatorGameMode::SpendEnergy(float Amount, const TCHAR* What)
{
	FGladiatorProfile& P = Profile();
	if (P.Energy < Amount)
	{
		Notify(FString::Printf(TEXT("You are too exhausted to %s. Eat at the taberna or sleep."), What), Bad);
		return false;
	}
	P.Energy -= Amount;
	return true;
}

void AGladiatorGameMode::AdvanceTime(float Hours)
{
	FGladiatorProfile& P = Profile();
	P.Hour += Hours;
	// Slow natural healing while awake
	P.Health = FMath::Min(P.EffectiveMaxHealth(), P.Health + Hours * 1.5f);
	if (APlayerGladiator* Pl = GetPlayer())
	{
		if (FightPhase == EFightPhase::None)
		{
			Pl->Health = FMath::Min(Pl->GetMaxHealth(), P.Health);
		}
	}
	if (World) World->SetTimeOfDay(P.Hour);
}

void AGladiatorGameMode::Sleep(bool bPassedOut, bool bAfterDefeat)
{
	FGladiatorProfile& P = Profile();
	P.Day += 1;
	P.Hour = bPassedOut ? 9.f : 6.5f;
	P.Energy = bPassedOut ? 60.f : 100.f;
	P.Injury = FMath::Max(0.f, P.Injury - 8.f);
	P.Health = FMath::Min(P.EffectiveMaxHealth(), P.Health + P.MaxHealth() * 0.45f);
	P.AgeYears += 1.f / GladData::DaysPerYear;
	PalusHits = 0;
	bWarnedLate = false;
	if (APlayerGladiator* Sleeper = GetPlayer()) Sleeper->ClearWounds();

	ApplyProfileToPlayer();
	if (APlayerGladiator* Pl = GetPlayer())
	{
		Pl->SetActorLocation(World->BedSpot);
	}
	World->SetTimeOfDay(P.Hour);

	if (bPassedOut && !bAfterDefeat)
	{
		Notify(TEXT("You collapsed from exhaustion in the night, and woke late and aching."), Bad, 7.f);
	}
	Notify(FString::Printf(TEXT("Day %d dawns."), P.Day), Gold);

	if (P.AgeWhole() != LastAgeWhole)
	{
		LastAgeWhole = P.AgeWhole();
		Notify(FString::Printf(TEXT("A year has passed. You are now %d."), LastAgeWhole), Gold, 7.f);
		if (LastAgeWhole == GladData::MinFightAge(P.Location))
		{
			Notify(TEXT("You are old enough now: the arena will take you."), Gold, 8.f);
		}
	}

	GI()->SaveProfile();
	Notify(TEXT("Game saved."), FLinearColor(0.7f, 0.7f, 0.7f), 3.f);
}

void AGladiatorGameMode::DebugSkipDays(int32 Days)
{
	FGladiatorProfile& P = Profile();
	P.AgeYears += Days / GladData::DaysPerYear;
	P.Day += Days;
	P.Denarii += 100;
	Notify(FString::Printf(TEXT("[debug] +%d days, +100 denarii"), Days), FLinearColor(0.6f, 0.8f, 1.f));
}

void AGladiatorGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	for (int32 i = Messages.Num() - 1; i >= 0; --i)
	{
		Messages[i].TimeLeft -= DeltaSeconds;
		if (Messages[i].TimeLeft <= 0.f) Messages.RemoveAt(i);
	}
	BannerTime -= DeltaSeconds;

	if (bPhotoTour)
	{
		const double Now = FPlatformTime::Seconds();
		for (int32 i = 0; i < TourTimers.Num(); )
		{
			if (Now >= TourTimers[i].Key)
			{
				TFunction<void()> Fn = TourTimers[i].Value;
				TourTimers.RemoveAt(i);
				Fn();
			}
			else ++i;
		}
		TickPhotoTour(DeltaSeconds);
	}

	if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this))
	{
		const bool bInGameNow = GI() && GI()->bInGame;
		const EGLocation Loc = bInGameNow ? Profile().Location : EGLocation::Village;
		float Crowd = 0.f;
		if (FightPhase != EFightPhase::None && !bSpar)
		{
			Crowd = Loc == EGLocation::Rome ? 1.f : (Loc == EGLocation::Town ? 0.8f : 0.55f);
			if (FightPhase == EFightPhase::Outro) Crowd *= 1.2f;
		}
		FX->UpdateAtmosphere(Loc != EGLocation::Village, bInGameNow ? Profile().Hour : 10.f, Crowd);
	}

	if (!GI() || !GI()->bInGame || !World) return;

	APlayerGladiator* Pl = GetPlayer();
	FGladiatorProfile& P = Profile();

	if (P.Denarii > LastDenarii && LastDenarii >= 0)
	{
		if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this)) FX->PlayUISound(EGladSound::Coin);
	}
	LastDenarii = P.Denarii;

	if (FightPhase != EFightPhase::None)
	{
		TickBout(DeltaSeconds);
		return;
	}

	if (Flow == EGameFlow::Playing)
	{
		AdvanceTime(DeltaSeconds / GladData::SecondsPerGameHour);
		if (P.Hour >= 21.f && !bWarnedLate)
		{
			bWarnedLate = true;
			Notify(TEXT("Night is falling. Get to your bed before midnight."), Gold, 7.f);
		}
		if (P.Hour >= 24.f)
		{
			Sleep(true);
		}
	}

	// Carry a training sword inside the ludus.
	if (Pl)
	{
		const bool bInLudus = FVector::Dist2D(Pl->GetActorLocation(), World->LudusCenter) < World->LudusRadius;
		if (bInLudus != Pl->IsArmed())
		{
			Pl->SetArmed(bInLudus);
			if (bInLudus) Notify(TEXT("You take a wooden sword and shield from the rack."), FLinearColor(0.8f, 0.8f, 0.8f), 3.f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------------------------

void AGladiatorGameMode::Interact(AInteractable* Target)
{
	if (!Target || FightPhase != EFightPhase::None) return;

	switch (Target->Kind)
	{
	case EInteractKind::Dominus: OpenDominus(); break;
	case EInteractKind::TaskPoint: TryAdvanceTask(Target); break;
	case EInteractKind::Bed:
	{
		FMenu M;
		M.Title = TEXT("Your bed");
		M.Body = Profile().Hour < 18.f ? TEXT("It is still day. Sleep anyway? The day ends, you heal, and the game is saved.")
			: TEXT("A straw mattress in the slave quarters. Sleep until dawn? You heal, and the game is saved.");
		M.Options.Add({ TEXT("Sleep"), true, [this] { Sleep(false); } });
		M.Options.Add({ TEXT("Not yet"), true, [] {} });
		OpenMenu(M);
		break;
	}
	case EInteractKind::Medicus: OpenMedicus(); break;
	case EInteractKind::Taberna: OpenTaberna(); break;
	case EInteractKind::Armourer: OpenArmourer(); break;
	case EInteractKind::Doctore: OpenDoctore(); break;
	case EInteractKind::LiftingStone: UseLiftingStone(); break;
	case EInteractKind::ArenaGate: OpenArenaGate(); break;
	case EInteractKind::Travel: OpenTravel(); break;
	case EInteractKind::TrainingDummy:
		Notify(TEXT("Strike the palus with light (left click) and heavy (F) attacks to train your weapon skill."));
		break;
	default: break;
	}
}

// ---------------------------------------------------------------------------------------------
// Chores
// ---------------------------------------------------------------------------------------------

void AGladiatorGameMode::OpenDominus()
{
	FGladiatorProfile& P = Profile();
	FMenu M;
	M.Title = TEXT("Dominus Gaius Valerius Felix");
	const FTaskDef* Active = GladData::FindTask(P.ActiveTask);
	if (Active)
	{
		M.Body = FString::Printf(TEXT("\"Why are you standing here? %s!\"\n\nCurrent chore: %s"),
			*Active->StepText[FMath::Clamp(P.ActiveStep, 0, Active->StepText.Num() - 1)], *Active->Title);
	}
	else if (P.Hour >= 20.f)
	{
		M.Body = TEXT("\"It is late. Go to your bed; there will be work at dawn.\"");
	}
	else
	{
		M.Body = TEXT("\"There is always work in this house. Do it well and you will have a coin or two for your purse.\"");
	}
	M.Options.Add({ TEXT("Ask for work"), !Active && P.Hour < 20.f, [this] { GiveTask(); } });
	M.Options.Add({ TEXT("Abandon the current chore"), Active != nullptr, [this] {
		Profile().ActiveTask = NAME_None;
		Profile().Fama = FMath::Max(0, Profile().Fama - 1);
		Notify(TEXT("The dominus scowls. \"Useless.\""), Bad);
		RefreshMarkers();
	} });
	M.Options.Add({ TEXT("Ask about the games"), true, [this] {
		FMenu Info;
		Info.Title = TEXT("The games");
		const FGladiatorProfile& Pr = Profile();
		Info.Body = FString::Printf(TEXT("\"The editor of the games in %s takes fighters from the age of %d. You are %d.\n\n%s\n\n"
			"Train at the ludus: strike the palus, lift the stones, spar with the Doctore. Win in the arena and the crowd will know your name.\""),
			*GladData::LocationName(Pr.Location), GladData::MinFightAge(Pr.Location), Pr.AgeWhole(), *NextOpponentSummary());
		Info.Options.Add({ TEXT("Leave"), true, [] {} });
		OpenMenu(Info);
	} });
	M.Options.Add({ TEXT("Leave"), true, [] {} });
	OpenMenu(M);
}

void AGladiatorGameMode::GiveTask()
{
	FGladiatorProfile& P = Profile();
	TArray<const FTaskDef*> Options;
	for (const FTaskDef& T : GladData::Tasks())
	{
		if (T.Location == P.Location && T.Id != LastTask) Options.Add(&T);
	}
	if (Options.Num() == 0) return;
	const FTaskDef* T = Options[FMath::RandRange(0, Options.Num() - 1)];
	if (P.Energy < T->Energy)
	{
		Notify(TEXT("\"You look half dead. Eat something, or sleep, and come back.\""), Bad);
		return;
	}
	P.ActiveTask = T->Id;
	P.ActiveStep = 0;
	LastTask = T->Id;
	Notify(FString::Printf(TEXT("New chore: %s"), *T->Title), Gold);
	RefreshMarkers();
}

void AGladiatorGameMode::TryAdvanceTask(AInteractable* Point)
{
	FGladiatorProfile& P = Profile();
	const FTaskDef* T = GladData::FindTask(P.ActiveTask);
	if (!T || !T->Steps.IsValidIndex(P.ActiveStep) || T->Steps[P.ActiveStep] != Point->Id)
	{
		Notify(FString::Printf(TEXT("%s: nothing to do here right now."), *Point->Label));
		return;
	}

	const float StepShare = 1.f / T->Steps.Num();
	if (!SpendEnergy(T->Energy * StepShare, TEXT("work")))
	{
		return;
	}
	if (APlayerGladiator* Pl = GetPlayer())
	{
		Pl->StartWorking(1.2f);
	}
	AdvanceTime(T->Hours * StepShare);
	P.ActiveStep++;

	if (P.ActiveStep >= T->Steps.Num())
	{
		P.Denarii += T->Reward;
		P.TasksDone++;
		TArray<FString> Gains;
		if (T->Str > 0.f) Gains.Add(StatLine(TEXT("Strength"), Gain(P.Strength, T->Str)));
		if (T->Con > 0.f) Gains.Add(StatLine(TEXT("Constitution"), Gain(P.Constitution, T->Con)));
		if (T->Agi > 0.f) Gains.Add(StatLine(TEXT("Agility"), Gain(P.Agility, T->Agi)));
		Notify(FString::Printf(TEXT("Chore done: %s.  +%d denarii"), *T->Title, T->Reward), Good, 6.f);
		if (Gains.Num()) Notify(FString::Join(Gains, TEXT("   ")), Good, 6.f);
		P.ActiveTask = NAME_None;
		P.ActiveStep = 0;
		ApplyProfileToPlayer();
	}
	else
	{
		Notify(T->StepText[P.ActiveStep], Gold);
	}
	RefreshMarkers();
}

void AGladiatorGameMode::RefreshMarkers()
{
	AInteractable* Target = GetObjectiveTarget();
	for (TActorIterator<AInteractable> It(GetWorld()); It; ++It)
	{
		It->SetMarked(*It == Target);
	}
}

FString AGladiatorGameMode::GetObjectiveText() const
{
	if (!GI() || !GI()->bInGame) return FString();
	const FGladiatorProfile& P = Profile();
	if (FightPhase != EFightPhase::None)
	{
		return bSpar ? TEXT("Spar: bring the Doctore to his knees") : TEXT("Defeat your opponent");
	}
	if (const FTaskDef* T = GladData::FindTask(P.ActiveTask))
	{
		return FString::Printf(TEXT("%s: %s"), *T->Title, *T->StepText[FMath::Clamp(P.ActiveStep, 0, T->StepText.Num() - 1)]);
	}
	if (P.Hour >= 21.f) return TEXT("Go to your bed and sleep");
	if (P.Energy < 15.f) return TEXT("You are exhausted: eat at the taberna or sleep");
	if (P.bTravelUnlocked) return TEXT("Champion of this arena: take the road onwards when you are ready");
	if (P.AgeWhole() >= GladData::MinFightAge(P.Location)) return TEXT("Work for the Dominus, train at the ludus, or fight in the arena");
	return TEXT("Work for the Dominus, or train at the ludus");
}

AInteractable* AGladiatorGameMode::GetObjectiveTarget() const
{
	if (!GI() || !GI()->bInGame || FightPhase != EFightPhase::None) return nullptr;
	const FGladiatorProfile& P = Profile();
	FName Want = NAME_None;
	if (const FTaskDef* T = GladData::FindTask(P.ActiveTask))
	{
		Want = T->Steps.IsValidIndex(P.ActiveStep) ? T->Steps[P.ActiveStep] : NAME_None;
	}
	else if (P.Hour >= 21.f)
	{
		Want = TEXT("Bed");
	}
	else if (P.bTravelUnlocked)
	{
		Want = TEXT("Travel");
	}
	if (Want.IsNone()) return nullptr;
	for (TActorIterator<AInteractable> It(GetWorld()); It; ++It)
	{
		if (It->Id == Want) return *It;
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Shops and people
// ---------------------------------------------------------------------------------------------

void AGladiatorGameMode::OpenTaberna()
{
	FGladiatorProfile& P = Profile();
	const int32 K = PriceScale(P.Location);
	FMenu M;
	M.Title = TEXT("Taberna");
	M.Body = FString::Printf(TEXT("Smoke, garlic and cheap wine. You have %d denarii.\nEnergy %d / 100"), P.Denarii, FMath::RoundToInt(P.Energy));
	M.Options.Add({ FString::Printf(TEXT("Hot stew and bread - %d d.  (+30 energy, +10 health)"), 2 * K), P.Denarii >= 2 * K, [this, K] {
		FGladiatorProfile& Pr = Profile();
		Pr.Denarii -= 2 * K;
		Pr.Energy = FMath::Min(100.f, Pr.Energy + 30.f);
		Pr.Health = FMath::Min(Pr.EffectiveMaxHealth(), Pr.Health + 10.f);
		AdvanceTime(0.5f);
		Notify(TEXT("A full belly. +30 energy"), Good);
		OpenTaberna();
	} });
	M.Options.Add({ FString::Printf(TEXT("Cup of watered wine - %d d.  (+10 energy)"), K), P.Denarii >= K, [this, K] {
		FGladiatorProfile& Pr = Profile();
		Pr.Denarii -= K;
		Pr.Energy = FMath::Min(100.f, Pr.Energy + 10.f);
		AdvanceTime(0.25f);
		Notify(TEXT("The wine warms you. +10 energy"), Good);
		OpenTaberna();
	} });
	M.Options.Add({ FString::Printf(TEXT("Throw dice with the drovers - bet %d d."), 5 * K), P.Denarii >= 5 * K, [this, K] {
		FGladiatorProfile& Pr = Profile();
		AdvanceTime(0.5f);
		const int32 Roll = FMath::RandRange(1, 6) + FMath::RandRange(1, 6) + FMath::RandRange(1, 6);
		const int32 Theirs = FMath::RandRange(1, 6) + FMath::RandRange(1, 6) + FMath::RandRange(1, 6);
		if (Roll > Theirs)
		{
			Pr.Denarii += 5 * K;
			Notify(FString::Printf(TEXT("You roll %d against %d. Venus smiles! +%d denarii"), Roll, Theirs, 5 * K), Good);
		}
		else
		{
			Pr.Denarii -= 5 * K;
			Notify(FString::Printf(TEXT("You roll %d against %d. The dogs! -%d denarii"), Roll, Theirs, 5 * K), Bad);
		}
		OpenTaberna();
	} });
	M.Options.Add({ TEXT("Leave"), true, [] {} });
	OpenMenu(M);
}

void AGladiatorGameMode::OpenMedicus()
{
	FGladiatorProfile& P = Profile();
	const int32 Fee = GladData::MedicusFee(P.Location);
	FMenu M;
	M.Title = TEXT("Medicus");
	M.Body = FString::Printf(TEXT("The doctor looks you over.\n\nHealth %d / %d    Injuries %d%%\nYou have %d denarii."),
		FMath::RoundToInt(P.Health), FMath::RoundToInt(P.EffectiveMaxHealth()), FMath::RoundToInt(P.Injury), P.Denarii);
	M.Options.Add({ FString::Printf(TEXT("Set bones and stitch wounds - %d d.  (heals 40%% injury, full health)"), Fee * 2), P.Denarii >= Fee * 2 && (P.Injury > 0.f || P.Health < P.EffectiveMaxHealth()), [this, Fee] {
		FGladiatorProfile& Pr = Profile();
		Pr.Denarii -= Fee * 2;
		Pr.Injury = FMath::Max(0.f, Pr.Injury - 40.f);
		Pr.Health = Pr.EffectiveMaxHealth();
		AdvanceTime(1.f);
		ApplyProfileToPlayer();
		Notify(TEXT("The medicus works for an hour. You feel much better."), Good);
	} });
	M.Options.Add({ FString::Printf(TEXT("Herbal poultice - %d d.  (+30 health)"), Fee), P.Denarii >= Fee && P.Health < P.EffectiveMaxHealth(), [this, Fee] {
		FGladiatorProfile& Pr = Profile();
		Pr.Denarii -= Fee;
		Pr.Health = FMath::Min(Pr.EffectiveMaxHealth(), Pr.Health + 30.f);
		AdvanceTime(0.25f);
		ApplyProfileToPlayer();
		Notify(TEXT("+30 health"), Good);
	} });
	M.Options.Add({ TEXT("Leave"), true, [] {} });
	OpenMenu(M);
}

void AGladiatorGameMode::OpenArmourer()
{
	FGladiatorProfile& P = Profile();
	const TArray<FGearDef>& W = GladData::Weapons();
	const TArray<FGearDef>& A = GladData::Armours();
	FMenu M;
	M.Title = TEXT("Armourer");
	M.Body = FString::Printf(TEXT("Weapon: %s\nArmour: %s\nYou have %d denarii.\n\nYour gear goes with you into every bout."),
		*W[P.WeaponTier].Name, *A[P.ArmourTier].Name, P.Denarii);
	if (W.IsValidIndex(P.WeaponTier + 1))
	{
		const FGearDef& Next = W[P.WeaponTier + 1];
		M.Options.Add({ FString::Printf(TEXT("Buy %s - %d d.  (damage %.0f -> %.0f)"), *Next.Name, Next.Cost, GladData::WeaponDamage(P.WeaponTier), GladData::WeaponDamage(P.WeaponTier + 1)),
			P.Denarii >= Next.Cost, [this, Next] {
			Profile().Denarii -= Next.Cost;
			Profile().WeaponTier++;
			ApplyProfileToPlayer();
			Notify(FString::Printf(TEXT("You bought a %s."), *Next.Name), Good);
			OpenArmourer();
		} });
	}
	if (A.IsValidIndex(P.ArmourTier + 1))
	{
		const FGearDef& Next = A[P.ArmourTier + 1];
		M.Options.Add({ FString::Printf(TEXT("Buy %s - %d d.  (blocks %.0f%% -> %.0f%%)"), *Next.Name, Next.Cost, GladData::ArmourReduction(P.ArmourTier) * 100.f, GladData::ArmourReduction(P.ArmourTier + 1) * 100.f),
			P.Denarii >= Next.Cost, [this, Next] {
			Profile().Denarii -= Next.Cost;
			Profile().ArmourTier++;
			ApplyProfileToPlayer();
			Notify(FString::Printf(TEXT("You bought %s."), *Next.Name), Good);
			OpenArmourer();
		} });
	}
	M.Options.Add({ TEXT("Leave"), true, [] {} });
	OpenMenu(M);
}

void AGladiatorGameMode::UseLiftingStone()
{
	if (!SpendEnergy(10.f, TEXT("lift stones"))) return;
	FGladiatorProfile& P = Profile();
	if (APlayerGladiator* Pl = GetPlayer()) Pl->StartWorking(2.f);
	const float S = Gain(P.Strength, 0.5f);
	const float C = Gain(P.Constitution, 0.15f);
	AdvanceTime(0.75f);
	ApplyProfileToPlayer();
	Notify(FString::Printf(TEXT("You heave the stones until your arms shake.  %s   %s"), *StatLine(TEXT("Strength"), S), *StatLine(TEXT("Constitution"), C)), Good);
}

void AGladiatorGameMode::OpenDoctore()
{
	const FGladiatorProfile& P = Profile();
	FMenu M;
	M.Title = TEXT("The Doctore");
	M.Body = TEXT("A scarred old murmillo with a whip in his belt.\n\"So. You want to bleed for the crowd? Show me what you have.\"");
	const bool bFit = P.Energy >= 20.f && P.Health >= P.EffectiveMaxHealth() * 0.4f;
	M.Options.Add({ bFit ? TEXT("Spar with wooden swords (nobody dies)") : TEXT("Spar (you are too tired or hurt)"), bFit, [this] {
		Profile().Energy -= 20.f;
		BeginBout(MakeDoctoreDef(), true);
	} });
	M.Options.Add({ TEXT("Ask for advice"), true, [this] {
		FMenu Tip;
		Tip.Title = TEXT("The Doctore's advice");
		Tip.Body = TEXT("\"Light cuts are quick and cheap. Heavy blows break a guard, but they leave you open.\n\n"
			"Raise your shield (right mouse) when you see a man wind up. Every blow you block drains your stamina, "
			"and when it is gone your guard breaks.\n\n"
			"Roll away (space) and you are untouchable for a heartbeat.\n\n"
			"Strength makes you hit harder. Constitution gives you more blood to spill. "
			"Agility makes you quicker. Skill finds the gaps in armour.\"");
		Tip.Options.Add({ TEXT("Leave"), true, [] {} });
		OpenMenu(Tip);
	} });
	M.Options.Add({ TEXT("Leave"), true, [] {} });
	OpenMenu(M);
}

FOpponentDef AGladiatorGameMode::MakeDoctoreDef() const
{
	const FGladiatorProfile& P = Profile();
	const float Cap = P.Location == EGLocation::Rome ? 60.f : (P.Location == EGLocation::Town ? 40.f : 26.f);
	FOpponentDef D;
	D.Name = TEXT("The Doctore");
	D.Style = EFighterStyle::Murmillo;
	D.Str = FMath::Min(Cap, P.Strength + 2.f);
	D.Con = FMath::Min(Cap, P.Constitution + 2.f);
	D.Agi = FMath::Min(Cap, P.Agility);
	D.Skill = FMath::Min(Cap, P.Skill + 5.f);
	D.Colour = FLinearColor(0.45f, 0.1f, 0.08f);
	D.Taunt = TEXT("Again! Keep your shield up!");
	return D;
}

void AGladiatorGameMode::OpenArenaGate()
{
	FGladiatorProfile& P = Profile();
	const TArray<FOpponentDef>& Ladder = GladData::Ladder(P.Location);
	FMenu M;
	M.Title = P.Location == EGLocation::Rome ? TEXT("The Flavian Amphitheatre") : FString::Printf(TEXT("The arena of %s"), *GladData::LocationName(P.Location));

	if (!Ladder.IsValidIndex(P.ArenaRank))
	{
		M.Body = P.Location == EGLocation::Rome
			? TEXT("Your name is painted on every wall in Rome. There is no one left to fight.")
			: TEXT("You are the champion of this arena. The lanistae of bigger towns are asking about you. Take the road onwards.");
		M.Options.Add({ TEXT("Leave"), true, [] {} });
		OpenMenu(M);
		return;
	}

	const FOpponentDef& Foe = Ladder[P.ArenaRank];
	const int32 MinAge = GladData::MinFightAge(P.Location);
	const bool bAgeOk = P.AgeWhole() >= MinAge;
	const bool bFit = P.Energy >= 30.f && P.Health >= P.EffectiveMaxHealth() * 0.5f && P.Injury < 60.f;

	M.Body = FString::Printf(TEXT("%s\n\nNext bout (%d of %d):  %s, %s\nPurse: %d denarii\n\n\"%s\""),
		*NextOpponentSummary(), P.ArenaRank + 1, Ladder.Num(), *Foe.Name, *GladData::StyleName(Foe.Style), Foe.Prize, *Foe.Taunt);
	if (!bAgeOk)
	{
		M.Body += FString::Printf(TEXT("\n\nThe editor laughs at you. \"Come back when you are %d, child.\""), MinAge);
	}
	else if (!bFit)
	{
		M.Body += TEXT("\n\nYou are in no state to fight: you need energy 30+, at least half health, and injuries under 60%.");
	}
	M.Options.Add({ TEXT("Fight!  (the game is saved first)"), bAgeOk && bFit, [this, Foe] {
		GI()->SaveProfile();
		BeginBout(Foe, false);
	} });
	M.Options.Add({ TEXT("Not today"), true, [] {} });
	OpenMenu(M);
}

FString AGladiatorGameMode::NextOpponentSummary() const
{
	const FGladiatorProfile& P = Profile();
	const TArray<FOpponentDef>& Ladder = GladData::Ladder(P.Location);
	if (!Ladder.IsValidIndex(P.ArenaRank))
	{
		return TEXT("You have beaten every fighter here.");
	}
	const FOpponentDef& F = Ladder[P.ArenaRank];
	const float Mine = P.Strength + P.Constitution + P.Agility + P.Skill * 1.5f + P.WeaponTier * 6 + P.ArmourTier * 6;
	const float Theirs = F.Str + F.Con + F.Agi + F.Skill * 1.5f + F.WeaponTier * 6 + F.ArmourTier * 6;
	const float Ratio = Mine / FMath::Max(1.f, Theirs);
	const TCHAR* Odds = Ratio > 1.2f ? TEXT("the bookmakers favour you")
		: Ratio > 0.95f ? TEXT("an even match")
		: Ratio > 0.75f ? TEXT("the odds are against you")
		: TEXT("the bookmakers will not even take bets on you");
	return FString::Printf(TEXT("Next: %s the %s - %s."), *F.Name, *GladData::StyleName(F.Style), Odds);
}

void AGladiatorGameMode::OpenTravel()
{
	FGladiatorProfile& P = Profile();
	const EGLocation Next = P.Location == EGLocation::Village ? EGLocation::Town : EGLocation::Rome;
	FMenu M;
	M.Title = FString::Printf(TEXT("The road to %s"), *GladData::LocationName(Next));
	if (!P.bTravelUnlocked)
	{
		M.Body = FString::Printf(TEXT("A mule cart waits on the road to %s. You are not ready yet: become champion of the arena here first."), *GladData::LocationName(Next));
		M.Options.Add({ TEXT("Leave"), true, [] {} });
		OpenMenu(M);
		return;
	}
	M.Body = Next == EGLocation::Town
		? TEXT("Word of your victories has reached Capua, home of the most famous ludus in Italia. "
			"Dominus Valerius is moving his household to his town house there, and he will hire you out to the lanista. Bigger crowds. Bigger purses. Deadlier men.")
		: TEXT("A messenger from Rome: the Emperor's games need fighters, and your name has been spoken in the palace. "
			"The household moves to Rome. In the Flavian Amphitheatre waits Tigris, Lion of the Empire, unbeaten in sixty-four fights.");
	M.Options.Add({ FString::Printf(TEXT("Travel to %s"), *GladData::LocationName(Next)), true, [this, Next] {
		FGladiatorProfile& Pr = Profile();
		Pr.Location = Next;
		Pr.ArenaRank = 0;
		Pr.bTravelUnlocked = false;
		Pr.ActiveTask = NAME_None;
		Pr.Day += 3;
		Pr.AgeYears += 3.f / GladData::DaysPerYear;
		Pr.Hour = 8.f;
		Pr.Energy = 100.f;
		GI()->SaveProfile();
		ReloadLocation();
	} });
	M.Options.Add({ TEXT("Not yet"), true, [] {} });
	OpenMenu(M);
}

// ---------------------------------------------------------------------------------------------
// Training and bouts
// ---------------------------------------------------------------------------------------------

void AGladiatorGameMode::OnPlayerHitSomething(AGladiatorCharacter* Attacker, AActor* Victim, float Damage, bool bBlocked)
{
	AInteractable* Post = Cast<AInteractable>(Victim);
	if (!Post || Post->Kind != EInteractKind::TrainingDummy) return;

	FGladiatorProfile& P = Profile();
	if (P.Energy < 5.f)
	{
		if (PalusHits % 5 == 0) Notify(TEXT("You are too exhausted to learn anything. Rest."), Bad);
		++PalusHits;
		return;
	}
	P.Energy -= 0.7f;
	const float S = Gain(P.Skill, 0.07f);
	Gain(P.Strength, 0.01f);
	AdvanceTime(0.02f);
	++PalusHits;
	if (PalusHits % 10 == 0)
	{
		Notify(FString::Printf(TEXT("Your technique improves. Skill %.1f"), P.Skill), Good, 3.f);
	}
	if (APlayerGladiator* Pl = GetPlayer())
	{
		Pl->Skill = P.Skill;
		Pl->Strength = P.Strength;
	}
	(void)S;
}

void AGladiatorGameMode::BeginBout(const FOpponentDef& Def, bool bInSpar)
{
	APlayerGladiator* Pl = GetPlayer();
	if (!Pl) return;
	const FGladiatorProfile& P = Profile();

	CurrentFoe = Def;
	bSpar = bInSpar;
	if (UGladFXSubsystem* FX = UGladFXSubsystem::Get(this)) FX->ClearStains();
	Pl->ClearWounds();
	if (!bParryTipShown)
	{
		bParryTipShown = true;
		Notify(TEXT("Tip: raise your shield just as a blow lands to PARRY. A parried fighter is open to a riposte."), Gold, 9.f);
	}

	FVector PlayerSpot, FoeSpot;
	if (bSpar)
	{
		PlayerSpot = World->SparPlayerSpot;
		FoeSpot = World->SparFoeSpot;
	}
	else
	{
		PlayerSpot = World->ArenaCenter + FVector(0, 600, 100);
		FoeSpot = World->ArenaCenter + FVector(0, -600, 100);
		World->SetCrowdVisible(true);
	}

	// The player's own look in the arena changes as the career grows.
	const EFighterStyle PlayerStyle = bSpar ? EFighterStyle::Slave
		: (P.Location == EGLocation::Village ? EFighterStyle::Tiro : EFighterStyle::Murmillo);
	Pl->BuildLook(PlayerStyle, P.bFemale ? FLinearColor(0.55f, 0.15f, 0.3f) : FLinearColor(0.2f, 0.25f, 0.55f), P.bFemale);
	Pl->InitStats(P.Strength, P.Constitution, P.Agility, P.Skill, bSpar ? 0 : P.WeaponTier, bSpar ? 0 : P.ArmourTier, P.Injury / 150.f);
	Pl->Health = FMath::Clamp(P.Health, 1.f, Pl->GetMaxHealth());
	Pl->bNonLethal = bSpar;
	Pl->SetArmed(true);
	Pl->SetActorLocation(PlayerSpot, false, nullptr, ETeleportType::ResetPhysics);
	Pl->SetActorRotation((FoeSpot - PlayerSpot).Rotation());
	Pl->GetCharacterMovement()->StopMovementImmediately();

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Opponent = GetWorld()->SpawnActor<AOpponentGladiator>(AOpponentGladiator::StaticClass(), FoeSpot, (PlayerSpot - FoeSpot).Rotation(), SP);
	if (Opponent)
	{
		Opponent->DisplayName = Def.Name;
		Opponent->BuildLook(Def.Style, Def.Colour, false, FMath::RandBool());
		Opponent->InitStats(Def.Str, Def.Con, Def.Agi, Def.Skill, Def.WeaponTier, Def.ArmourTier, 0.f);
		Opponent->SetArmed(true);
		Opponent->bNonLethal = bSpar;
		Opponent->FocusTarget = Pl;
		Opponent->bActive = false;
	}
	Pl->FocusTarget = Opponent;
	Pl->SetLockTarget(Opponent);

	FightPhase = EFightPhase::Intro;
	FightPhaseTime = 0.f;
	Banner = bSpar ? TEXT("Sparring with the Doctore") : FString::Printf(TEXT("%s  vs  %s"), *P.Name, *Def.Name);
	BannerTime = 3.f;
	if (!bSpar)
	{
		Notify(FString::Printf(TEXT("%s: \"%s\""), *Def.Name, *Def.Taunt), Gold, 4.f);
	}
}

void AGladiatorGameMode::TickBout(float Dt)
{
	FightPhaseTime += Dt;
	APlayerGladiator* Pl = GetPlayer();
	if (!Pl || !Opponent)
	{
		FightPhase = EFightPhase::None;
		return;
	}

	switch (FightPhase)
	{
	case EFightPhase::Intro:
		if (FightPhaseTime > 3.f)
		{
			FightPhase = EFightPhase::Fighting;
			FightPhaseTime = 0.f;
			Opponent->bActive = true;
			Banner = bSpar ? TEXT("Begin!") : TEXT("PUGNATE!");
			BannerTime = 1.2f;
		}
		break;
	case EFightPhase::Fighting:
	{
		bool bOver = false;
		if (bSpar)
		{
			// A spar ends when someone is beaten down to a quarter of their health.
			if (Opponent->Health <= Opponent->GetMaxHealth() * 0.25f) { bOver = true; bPlayerWonBout = true; }
			else if (Pl->Health <= Pl->GetMaxHealth() * 0.25f) { bOver = true; bPlayerWonBout = false; }
			else if (FightPhaseTime > 90.f) { bOver = true; bPlayerWonBout = Pl->Health / Pl->GetMaxHealth() > Opponent->Health / Opponent->GetMaxHealth(); }
		}
		else
		{
			if (Opponent->IsDead()) { bOver = true; bPlayerWonBout = true; }
			else if (Pl->IsDead()) { bOver = true; bPlayerWonBout = false; }
		}
		if (bOver)
		{
			FightPhase = EFightPhase::Outro;
			FightPhaseTime = 0.f;
			Opponent->bActive = false;
			Pl->SetBlocking(false);
			Banner = bPlayerWonBout ? (bSpar ? TEXT("\"Good. Again tomorrow.\"") : TEXT("VICTORIA!")) : (bSpar ? TEXT("\"Pathetic. Get up.\"") : TEXT("Defeated..."));
			BannerTime = 3.f;
		}
		break;
	}
	case EFightPhase::Outro:
		if (FightPhaseTime > 3.5f)
		{
			EndBout(bPlayerWonBout);
		}
		break;
	default:
		break;
	}
}

void AGladiatorGameMode::EndBout(bool bPlayerWon)
{
	APlayerGladiator* Pl = GetPlayer();
	FGladiatorProfile& P = Profile();
	FightPhase = EFightPhase::None;

	const float MaxH = Pl->GetMaxHealth();
	const float DamageShare = Pl->DamageTakenThisFight / FMath::Max(1.f, MaxH);
	if (Opponent)
	{
		Opponent->Destroy();
		Opponent = nullptr;
	}
	Pl->SetLockTarget(nullptr);
	Pl->FocusTarget = nullptr;
	Pl->bNonLethal = false;
	World->SetCrowdVisible(false);

	if (bSpar)
	{
		P.Health = FMath::Max(Pl->Health, P.EffectiveMaxHealth() * 0.25f);
		const float S = Gain(P.Skill, bPlayerWon ? 1.2f : 0.6f);
		const float A = Gain(P.Agility, bPlayerWon ? 0.6f : 0.3f);
		const float C = Gain(P.Constitution, 0.3f);
		if (bPlayerWon) P.SparsWon++;
		AdvanceTime(1.f);
		Notify(FString::Printf(TEXT("%s   %s   %s"), *StatLine(TEXT("Skill"), S), *StatLine(TEXT("Agility"), A), *StatLine(TEXT("Constitution"), C)), Good, 6.f);
		Pl->Revive(1.f);
		ApplyProfileToPlayer();
		return;
	}

	if (bPlayerWon)
	{
		P.Denarii += CurrentFoe.Prize;
		P.Fama += CurrentFoe.Fama;
		P.FightsWon++;
		P.ArenaRank++;
		P.Injury = FMath::Min(90.f, P.Injury + DamageShare * 35.f);
		P.Health = FMath::Min(Pl->Health, P.EffectiveMaxHealth());
		P.Energy = FMath::Max(0.f, P.Energy - 30.f);
		Gain(P.Skill, 1.5f);
		Gain(P.Agility, 0.4f);
		AdvanceTime(3.f);

		Pl->Revive(1.f);
		ApplyProfileToPlayer();
		Pl->SetActorLocation(World->ArenaExit, false, nullptr, ETeleportType::ResetPhysics);

		FMenu M;
		M.bCanCancel = false;
		const TArray<FOpponentDef>& Ladder = GladData::Ladder(P.Location);
		if (P.ArenaRank >= Ladder.Num() && P.Location == EGLocation::Rome)
		{
			P.bChampionDefeated = true;
			M.Title = TEXT("Victor of Rome");
			M.Body = FString::Printf(TEXT("Tigris falls. Fifty thousand voices roar your name: %s! %s!\n\n"
				"The Emperor rises in his box and raises his hand. You are given the rudis, the wooden sword of freedom. "
				"The slave from the villa is free, rich and the most famous fighter in the Empire.\n\n"
				"Purse: %d denarii.  Fama: %d.  Record: %d wins, %d losses."),
				*P.Name, *P.Name, CurrentFoe.Prize, P.Fama, P.FightsWon, P.FightsLost);
			M.Options.Add({ TEXT("Live on as a free champion"), true, [] {} });
			M.Options.Add({ TEXT("Return to title"), true, [this] { GI()->SaveProfile(); GI()->bInGame = false; ReloadLocation(); } });
		}
		else
		{
			M.Title = TEXT("Victoria!");
			M.Body = FString::Printf(TEXT("%s lies in the sand. The crowd roars.\n\nPurse: +%d denarii\nFama: +%d\nInjuries now %d%%: see the medicus, or rest."),
				*CurrentFoe.Name, CurrentFoe.Prize, CurrentFoe.Fama, FMath::RoundToInt(P.Injury));
			if (P.ArenaRank >= Ladder.Num())
			{
				P.bTravelUnlocked = true;
				M.Body += FString::Printf(TEXT("\n\nYou are the champion of %s! The road to %s is open."),
					*GladData::LocationName(P.Location), *GladData::LocationName(P.Location == EGLocation::Village ? EGLocation::Town : EGLocation::Rome));
			}
			M.Options.Add({ TEXT("Continue"), true, [] {} });
		}
		GI()->SaveProfile();
		OpenMenu(M);
		RefreshMarkers();
		return;
	}

	// Defeat: the crowd decides. Missio (spared) or death.
	P.FightsLost++;
	const float MissioChance = FMath::Clamp(0.55f + P.Fama / 150.f + (CurrentFoe.Fama < 10 ? 0.15f : 0.f), 0.55f, 0.95f);
	if (FMath::FRand() < MissioChance)
	{
		P.Injury = FMath::Min(90.f, P.Injury + 45.f);
		P.Fama = FMath::Max(0, P.Fama - 3);
		P.Health = P.MaxHealth() * 0.1f;
		P.ActiveTask = NAME_None;
		Pl->Revive(0.1f);
		Sleep(true, true);
		FMenu M;
		M.bCanCancel = false;
		M.Title = TEXT("Missio");
		M.Body = TEXT("You lie in the sand with a blade at your throat. The editor looks to the crowd... and the crowd waves their cloths: spare them!\n\n"
			"You were carried out and woke days later, badly injured. See the medicus and rest before you fight again.");
		M.Options.Add({ TEXT("Continue"), true, [] {} });
		OpenMenu(M);
		return;
	}

	ShowGameOver(FString::Printf(TEXT("The crowd turned its thumbs. %s did not leave the arena of %s alive.\n\n"
		"Your last save was made just before the bout."), *P.Name, *GladData::LocationName(P.Location)));
}

// ---------------------------------------------------------------------------------------------
// Development photo tour
// ---------------------------------------------------------------------------------------------

void AGladiatorGameMode::Shot(const TCHAR* Name)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour"));
	FScreenshotRequest::RequestScreenshot(Dir / FString(Name) + TEXT(".png"), true, false);
	UE_LOG(LogGladiatorial, Log, TEXT("Tour shot %s"), Name);
}

void AGladiatorGameMode::PoseCamera(const FVector& At, float Yaw, float Pitch)
{
	if (APlayerGladiator* Pl = GetPlayer())
	{
		Pl->SetActorLocation(At, false, nullptr, ETeleportType::ResetPhysics);
		Pl->SetActorRotation(FRotator(0, Yaw, 0));
		if (AController* C = Pl->GetController()) C->SetControlRotation(FRotator(Pitch, Yaw, 0));
	}
}

void AGladiatorGameMode::TickPhotoTour(float Dt)
{
	TourClock += Dt;
	if (TourClock < (TourStep == 0 ? 12.f : 2.5f)) return;
	TourClock = 0.f;

	UGladiatorGameInstance* G = GI();
	FGladiatorProfile& P = G->Profile;
	auto Pl = [this] { return GetPlayer(); };
	auto After = [this](double Seconds, TFunction<void()> Fn) { TourTimers.Add({ FPlatformTime::Seconds() + Seconds, MoveTemp(Fn) }); };
	// Face the player and the opponent at sword's length, AI paused, for staged combat shots.
	auto Duel = [this, Pl] {
		if (!Opponent || !Pl()) return;
		Opponent->bActive = false;
		Pl()->SetLockTarget(nullptr);
		Pl()->SetActorLocationAndRotation(World->ArenaCenter + FVector(0, 110, 100), FRotator(0, -90, 0));
		Opponent->SetActorLocationAndRotation(World->ArenaCenter + FVector(0, -70, 100), FRotator(0, 90, 0));
		if (AController* C = Pl()->GetController()) C->SetControlRotation(FRotator(-12, -60, 0));
	};

	// Each entry runs on its own beat, so a screenshot never catches a teleport mid-frame.
	TArray<TFunction<void()>> Steps;
	if (G->TourStage == 0)
	{
		Steps = {
			[&] { Shot(TEXT("01_title")); },
			[&] { CloseMenu(); G->NewGame(TEXT("Lucius"), false); P.Hour = 9.5f; StartPlaying(true); },
			[&] { Shot(TEXT("02_intro")); },
			[&] { CloseMenu(); PoseCamera(FVector(-900, 300, 100), -20.f, -12.f); },
			[&] { Shot(TEXT("03_villa_atrium")); },
			[&] { OpenDominus(); },
			[&] { Shot(TEXT("04_dominus_dialogue")); },
			[&] { MenuChoose(0); },
			[&] { Shot(TEXT("05_first_chore")); },
			[&] { PoseCamera(FVector(7600, 300, 100), 0.f, -8.f); },
			[&] { Shot(TEXT("06_village_square")); },
			[&] { PoseCamera(FVector(-1500, 3900, 100), 60.f, -14.f); },
			[&] { Shot(TEXT("07_farm")); },
			[&] { PoseCamera(World->LudusCenter + FVector(900, 400, 100), 200.f, -12.f); },
			[&] { Pl()->TryHeavyAttack(); },
			[&] { Shot(TEXT("08_ludus")); },
			[&] { Flow = EGameFlow::Profile; },
			[&] { Shot(TEXT("09_profile")); },
			[&] { CloseMenu(); PoseCamera(World->ArenaExit + FVector(0, 1800, 300), -90.f, -4.f); },
			[&] { Shot(TEXT("10_arena_outside")); },
			[&] { P.AgeYears = 16.f; BeginBout(GladData::Ladder(EGLocation::Village)[0], false); },
			[&] { Shot(TEXT("11_bout_intro")); },
			[&] { },
			[&] { Pl()->TryLightAttack(); },
			[&] { Shot(TEXT("12_bout_fight")); },
			[&] { Duel(); },
			[&] { Pl()->TryHeavyAttack(); After(0.95, [this] { Shot(TEXT("12b_heavy_hit_blood")); }); },
			[&] { Duel(); },
			[&] {
				// Parry: the guard goes up 0.12 s into the opponent's cut, inside the parry window.
				Opponent->TryLightAttack();
				After(0.12, [this] { if (GetPlayer()) GetPlayer()->SetBlocking(true); });
				After(0.44, [this] { Shot(TEXT("12c_parry")); });
				After(0.6, [this] { if (APlayerGladiator* Me = GetPlayer()) { Me->SetBlocking(false); Me->TryLightAttack(); } });
				After(1.0, [this] { Shot(TEXT("12d_riposte")); });
			},
			[&] { if (Opponent) Opponent->bActive = true; },
			[&] { Pl()->SetFirstPerson(true); },
			[&] { Shot(TEXT("13_bout_first_person")); },
			[&] { Pl()->SetFirstPerson(false); if (Opponent) Opponent->ReceiveHit(Pl(), 9999.f, true); },
			[&] { },
			[&] { Shot(TEXT("14_victory")); },
			[&] { CloseMenu(); P.Hour = 19.4f; World->SetTimeOfDay(P.Hour); PoseCamera(FVector(5000, 600, 100), 180.f, -5.f); },
			[&] { Shot(TEXT("15_evening")); },
			[&] { G->TourStage = 1; P.Location = EGLocation::Town; P.Hour = 11.f; ReloadLocation(); },
		};
	}
	else if (G->TourStage == 1)
	{
		Steps = {
			[&] { CloseMenu(); PoseCamera(FVector(6800, -300, 100), 0.f, -6.f); },
			[&] { Shot(TEXT("16_capua_forum")); },
			[&] { PoseCamera(World->ArenaExit + FVector(-1200, 3000, 500), -100.f, -2.f); },
			[&] { Shot(TEXT("17_capua_arena")); },
			[&] { G->TourStage = 2; P.Location = EGLocation::Rome; P.Hour = 15.f; ReloadLocation(); },
		};
	}
	else
	{
		Steps = {
			[&] { CloseMenu(); PoseCamera(World->ArenaExit + FVector(-2500, 5000, 900), -105.f, 6.f); },
			[&] { Shot(TEXT("18_rome_colosseum")); },
			[&] { PoseCamera(FVector(7000, -500, 100), 0.f, -4.f); },
			[&] { Shot(TEXT("19_rome_forum")); },
			[&] { P.AgeYears = 21.f; BeginBout(GladData::Ladder(EGLocation::Rome).Last(), false); },
			[&] { }, [&] { },
			[&] { Pl()->SetBlocking(true); },
			[&] { Shot(TEXT("20_colosseum_bout")); },
			[&] { UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false); },
		};
	}

	if (Steps.IsValidIndex(TourStep))
	{
		Steps[TourStep++]();
	}
}
