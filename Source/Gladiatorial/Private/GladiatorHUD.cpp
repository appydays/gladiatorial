#include "GladiatorHUD.h"
#include "GladFX.h"
#include "GladiatorGameMode.h"
#include "GladiatorPlayerController.h"
#include "PlayerGladiator.h"
#include "OpponentGladiator.h"
#include "Interactable.h"
#include "GladAssets.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	const FLinearColor Ink(0.02f, 0.015f, 0.01f, 0.72f);
	const FLinearColor InkLight(0.05f, 0.035f, 0.02f, 0.55f);
	const FLinearColor Parchment(0.95f, 0.9f, 0.78f);
	const FLinearColor Gold(1.f, 0.78f, 0.3f);
	const FLinearColor Dim(0.65f, 0.6f, 0.52f);
	const FLinearColor RedBar(0.75f, 0.1f, 0.08f);
	const FLinearColor StaminaBar(0.85f, 0.7f, 0.15f);
	const FLinearColor EnergyBar(0.25f, 0.5f, 0.85f);

	FString Clock(float Hour)
	{
		const int32 H = FMath::FloorToInt(Hour) % 24;
		const int32 M = FMath::FloorToInt(FMath::Frac(Hour) * 60.f / 10.f) * 10;
		return FString::Printf(TEXT("%02d:%02d"), H, M);
	}
}

// ---------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------

void AGladiatorHUD::Panel(float X, float Y, float W, float H, const FLinearColor& C)
{
	DrawRect(C, X, Y, W, H);
}

float AGladiatorHUD::TextWidth(const FString& Str, float Size, bool bLarge)
{
	float W = 0, H = 0;
	GetTextSize(Str, W, H, GladAssets::Font(bLarge), Size * S);
	return W;
}

void AGladiatorHUD::Text(const FString& Str, float X, float Y, const FLinearColor& C, float Size, bool bCenter, bool bLarge)
{
	if (Str.IsEmpty()) return;
	UFont* F = GladAssets::Font(bLarge);
	if (bCenter)
	{
		X -= TextWidth(Str, Size, bLarge) * 0.5f;
	}
	DrawText(Str, FLinearColor(0, 0, 0, C.A * 0.8f), X + 2.f * S, Y + 2.f * S, F, Size * S);
	DrawText(Str, C, X, Y, F, Size * S);
}

void AGladiatorHUD::Bar(float X, float Y, float W, float H, float Frac, const FLinearColor& C, const FString& Label)
{
	Panel(X - 2 * S, Y - 2 * S, W + 4 * S, H + 4 * S, Ink);
	Panel(X, Y, W * FMath::Clamp(Frac, 0.f, 1.f), H, C);
	if (!Label.IsEmpty())
	{
		Text(Label, X + 8 * S, Y + H * 0.5f - 11 * S, Parchment, 0.9f);
	}
}

TArray<FString> AGladiatorHUD::Wrap(const FString& Str, float Width, float Size)
{
	TArray<FString> Out;
	TArray<FString> Paragraphs;
	Str.ParseIntoArray(Paragraphs, TEXT("\n"), false);
	for (const FString& Para : Paragraphs)
	{
		if (Para.IsEmpty())
		{
			Out.Add(FString());
			continue;
		}
		TArray<FString> Words;
		Para.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (TextWidth(Try, Size) > Width && !Line.IsEmpty())
			{
				Out.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Try;
			}
		}
		Out.Add(Line);
	}
	return Out;
}

const AGladiatorHUD::FButton* AGladiatorHUD::HitTest(const FVector2D& Pos) const
{
	for (int32 i = Buttons.Num() - 1; i >= 0; --i)
	{
		if (Buttons[i].Rect.IsInside(Pos)) return &Buttons[i];
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------------------------

void AGladiatorHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;

	S = Canvas->ClipY / 1080.f;
	Buttons.Reset();

	AGladiatorGameMode* GM = GetWorld()->GetAuthGameMode<AGladiatorGameMode>();
	APlayerGladiator* P = Cast<APlayerGladiator>(GetOwningPawn());
	if (!GM) return;

	const EGameFlow Flow = GM->GetFlow();

	if (Flow != EGameFlow::Title && P)
	{
		DrawObjective(GM, P);
		DrawFight(GM, P);
		DrawFloatTexts();
		DrawStatus(GM, P);
		DrawMessages(GM);
		if (Flow == EGameFlow::Playing)
		{
			DrawTouchControls(GM, P);
		}
	}

	if (Flow == EGameFlow::Menu || Flow == EGameFlow::Title)
	{
		DrawMenu(GM);
	}
	else if (Flow == EGameFlow::Profile)
	{
		DrawProfile(GM);
	}

	HandlePointer(GM, P);
}

// ---------------------------------------------------------------------------------------------
// In-game HUD
// ---------------------------------------------------------------------------------------------

void AGladiatorHUD::DrawStatus(AGladiatorGameMode* GM, APlayerGladiator* P)
{
	const FGladiatorProfile& Pr = GM->Profile();
	const float X = 30 * S, Y = 26 * S;

	Panel(X - 12 * S, Y - 10 * S, 430 * S, 92 * S, InkLight);
	Text(FString::Printf(TEXT("%s, age %d"), *Pr.Name, Pr.AgeWhole()), X, Y, Parchment, 1.05f, false, false);
	Text(FString::Printf(TEXT("Day %d   %s   %s"), Pr.Day, *Clock(Pr.Hour), *GladData::LocationName(Pr.Location)), X, Y + 28 * S, Dim, 0.95f);
	Text(FString::Printf(TEXT("%d denarii      Fama %d"), Pr.Denarii, Pr.Fama), X, Y + 54 * S, Gold, 0.95f);

	// Bars bottom-left (above the touch joystick on mobile)
	const bool bTouch = Cast<AGladiatorPlayerController>(PlayerOwner) && Cast<AGladiatorPlayerController>(PlayerOwner)->UsesTouchUI();
	const float BX = bTouch ? (Canvas->ClipX * 0.5f - 210 * S) : 30 * S;
	const float BY = Canvas->ClipY - (bTouch ? 120 : 140) * S;
	const float BW = 420 * S, BH = 24 * S;
	const float MaxH = P->GetMaxHealth();
	Bar(BX, BY, BW, BH, P->Health / FMath::Max(1.f, MaxH), RedBar, FString::Printf(TEXT("Health %d / %d"), FMath::RoundToInt(P->Health), FMath::RoundToInt(MaxH)));
	Bar(BX, BY + 32 * S, BW * 0.8f, BH * 0.75f, P->Stamina / P->GetMaxStamina(), StaminaBar, TEXT(""));
	Bar(BX, BY + 58 * S, BW * 0.8f, BH * 0.75f, Pr.Energy / 100.f, EnergyBar, TEXT(""));
	Text(TEXT("Stamina"), BX + BW * 0.8f + 10 * S, BY + 28 * S, Dim, 0.8f);
	Text(TEXT("Energy"), BX + BW * 0.8f + 10 * S, BY + 54 * S, Dim, 0.8f);
	if (Pr.Injury > 1.f)
	{
		Text(FString::Printf(TEXT("Injured %d%%"), FMath::RoundToInt(Pr.Injury)), BX + BW + 12 * S, BY, FLinearColor(1.f, 0.45f, 0.35f), 0.9f);
	}

	// Interaction prompt
	if (GM->GetFightPhase() == EFightPhase::None && GM->GetFlow() == EGameFlow::Playing)
	{
		if (AInteractable* I = P->GetFocusInteractable())
		{
			const FString Key = bTouch ? TEXT("USE") : TEXT("E");
			const FString Prompt = FString::Printf(TEXT("[%s]  %s"), *Key, *I->Label);
			const float W = TextWidth(Prompt, 1.15f) + 40 * S;
			Panel(Canvas->ClipX * 0.5f - W * 0.5f, Canvas->ClipY * 0.68f, W, 44 * S, Ink);
			Text(Prompt, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.68f + 9 * S, Parchment, 1.15f, true);
		}
	}

	// View hint
	if (!bTouch && GM->GetFlow() == EGameFlow::Playing)
	{
		Text(TEXT("Tab profile   V camera   Esc menu"), Canvas->ClipX - 340 * S, Canvas->ClipY - 40 * S, FLinearColor(1, 1, 1, 0.45f), 0.8f);
	}
}

void AGladiatorHUD::DrawObjective(AGladiatorGameMode* GM, APlayerGladiator* P)
{
	const FString Obj = GM->GetObjectiveText();
	if (!Obj.IsEmpty())
	{
		const float W = FMath::Min(TextWidth(Obj, 1.f) + 50 * S, Canvas->ClipX * 0.6f);
		Panel(Canvas->ClipX * 0.5f - W * 0.5f, 18 * S, W, 40 * S, InkLight);
		Text(Obj, Canvas->ClipX * 0.5f, 26 * S, Gold, 1.f, true);
	}

	AInteractable* Target = GM->GetObjectiveTarget();
	if (!Target || !PlayerOwner || !PlayerOwner->PlayerCameraManager) return;

	const FVector World = Target->GetActorLocation() + FVector(0, 0, 330);
	const FVector CamLoc = PlayerOwner->PlayerCameraManager->GetCameraLocation();
	const FVector CamFwd = PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector();
	const bool bBehind = FVector::DotProduct(World - CamLoc, CamFwd) < 0.f;
	FVector Screen = Project(World, false);
	FVector2D Pos(Screen.X, Screen.Y);
	const float Margin = 60 * S;
	if (bBehind)
	{
		Pos = FVector2D(Canvas->ClipX - Pos.X, Canvas->ClipY - Margin);
	}
	Pos.X = FMath::Clamp(Pos.X, Margin, Canvas->ClipX - Margin);
	Pos.Y = FMath::Clamp(Pos.Y, Margin + 60 * S, Canvas->ClipY - Margin);

	const float R = 12 * S;
	DrawLine(Pos.X - R, Pos.Y, Pos.X, Pos.Y - R, Gold, 3 * S);
	DrawLine(Pos.X, Pos.Y - R, Pos.X + R, Pos.Y, Gold, 3 * S);
	DrawLine(Pos.X + R, Pos.Y, Pos.X, Pos.Y + R, Gold, 3 * S);
	DrawLine(Pos.X, Pos.Y + R, Pos.X - R, Pos.Y, Gold, 3 * S);
	const float Dist = FVector::Dist(P->GetActorLocation(), Target->GetActorLocation()) / 100.f;
	Text(FString::Printf(TEXT("%dm"), FMath::RoundToInt(Dist)), Pos.X, Pos.Y + 16 * S, Gold, 0.85f, true);
}

void AGladiatorHUD::DrawFight(AGladiatorGameMode* GM, APlayerGladiator* P)
{
	AOpponentGladiator* O = GM->GetOpponent();
	if (O && GM->GetFightPhase() != EFightPhase::None)
	{
		const float W = 600 * S;
		const float X = Canvas->ClipX * 0.5f - W * 0.5f;
		const float Y = 76 * S;
		Text(FString::Printf(TEXT("%s  -  %s"), *O->DisplayName, *GladData::StyleName(O->Style)), Canvas->ClipX * 0.5f, Y, Parchment, 1.1f, true);
		Bar(X, Y + 32 * S, W, 18 * S, O->Health / O->GetMaxHealth(), RedBar, TEXT(""));
		Bar(X + W * 0.2f, Y + 56 * S, W * 0.6f, 8 * S, O->Stamina / O->GetMaxStamina(), StaminaBar, TEXT(""));

		// Lock-on reticle on the opponent
		if (P->GetLockTarget() == O && PlayerOwner && PlayerOwner->PlayerCameraManager)
		{
			const FVector At = O->GetActorLocation() + FVector(0, 0, 40);
			if (FVector::DotProduct(At - PlayerOwner->PlayerCameraManager->GetCameraLocation(), PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector()) > 0.f)
			{
				const FVector Sc = Project(At, false);
				const float R = 9 * S;
				const FLinearColor C = O->IsWindingUp() ? FLinearColor(1.f, 0.2f, 0.1f) : FLinearColor(1, 1, 1, 0.7f);
				DrawLine(Sc.X - R, Sc.Y, Sc.X + R, Sc.Y, C, 2 * S);
				DrawLine(Sc.X, Sc.Y - R, Sc.X, Sc.Y + R, C, 2 * S);
			}
		}
	}

	float Alpha = 0.f;
	const FString Banner = GM->GetBanner(Alpha);
	if (!Banner.IsEmpty())
	{
		const FLinearColor C(Gold.R, Gold.G, Gold.B, Alpha);
		Panel(0, Canvas->ClipY * 0.36f, Canvas->ClipX, 110 * S, FLinearColor(0, 0, 0, 0.45f * Alpha));
		Text(Banner, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.36f + 28 * S, C, 2.0f, true, true);
	}
}

void AGladiatorHUD::DrawMessages(AGladiatorGameMode* GM)
{
	const TArray<FGameMessage>& Msgs = GM->GetMessages();
	float Y = 130 * S;
	for (const FGameMessage& M : Msgs)
	{
		const float A = FMath::Clamp(M.TimeLeft, 0.f, 1.f);
		const float W = TextWidth(M.Text, 0.95f) + 30 * S;
		Panel(20 * S, Y, W, 34 * S, FLinearColor(0, 0, 0, 0.45f * A));
		Text(M.Text, 35 * S, Y + 6 * S, FLinearColor(M.Colour.R, M.Colour.G, M.Colour.B, A), 0.95f);
		Y += 40 * S;
	}
}

// ---------------------------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------------------------

void AGladiatorHUD::DrawMenu(AGladiatorGameMode* GM)
{
	const FMenu* M = GM->GetMenu();
	if (!M) return;

	const float CW = Canvas->ClipX, CH = Canvas->ClipY;
	if (M->bTitleScreen)
	{
		Panel(0, 0, CW, CH, FLinearColor(0.02f, 0.01f, 0.0f, 0.45f));
		Panel(0, CH * 0.12f, CW, 190 * S, FLinearColor(0, 0, 0, 0.5f));
		Text(M->Title, CW * 0.5f, CH * 0.12f + 30 * S, Gold, M->Title.Len() > 14 ? 2.6f : 4.0f, true, true);
		Text(M->Body, CW * 0.5f, CH * 0.12f + 140 * S, Parchment, 1.1f, true);

		float Y = CH * 0.5f;
		for (int32 i = 0; i < M->Options.Num(); ++i)
		{
			const FMenuOption& O = M->Options[i];
			const bool bSel = i == GM->GetMenuIndex();
			const float W = FMath::Max(560 * S, TextWidth(O.Label, 1.3f) + 80 * S);
			const float X = CW * 0.5f - W * 0.5f;
			Panel(X, Y, W, 58 * S, bSel ? FLinearColor(0.45f, 0.12f, 0.06f, 0.85f) : Ink);
			Text(O.Label, CW * 0.5f, Y + 14 * S, O.bEnabled ? (bSel ? Gold : Parchment) : Dim, 1.3f, true);
			Buttons.Add({ FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + 58 * S)), TEXT("Menu"), i });
			Y += 72 * S;
		}
		Text(TEXT("A slice of the game built in Unreal Engine 5 - all art is placeholder"), CW * 0.5f, CH - 50 * S, FLinearColor(1, 1, 1, 0.35f), 0.8f, true);
		return;
	}

	// Dialogue box
	const float W = FMath::Min(1100 * S, CW * 0.9f);
	const float Pad = 34 * S;
	const TArray<FString> Lines = Wrap(M->Body, W - Pad * 2, 1.0f);
	const float LineH = 28 * S;
	const float OptH = 50 * S;
	const float H = Pad * 2 + 54 * S + Lines.Num() * LineH + 20 * S + M->Options.Num() * (OptH + 8 * S);
	const float X = CW * 0.5f - W * 0.5f;
	const float Y = FMath::Max(20 * S, CH * 0.5f - H * 0.5f);

	Panel(0, 0, CW, CH, FLinearColor(0, 0, 0, 0.35f));
	Panel(X, Y, W, H, FLinearColor(0.06f, 0.04f, 0.025f, 0.94f));
	Panel(X, Y, W, 4 * S, Gold);
	Text(M->Title, X + Pad, Y + Pad - 6 * S, Gold, 1.5f, false, true);

	float TY = Y + Pad + 54 * S;
	for (const FString& L : Lines)
	{
		Text(L, X + Pad, TY, Parchment, 1.0f);
		TY += LineH;
	}
	TY += 20 * S;
	for (int32 i = 0; i < M->Options.Num(); ++i)
	{
		const FMenuOption& O = M->Options[i];
		const bool bSel = i == GM->GetMenuIndex();
		Panel(X + Pad, TY, W - Pad * 2, OptH, bSel ? FLinearColor(0.45f, 0.12f, 0.06f, 0.9f) : FLinearColor(1, 1, 1, 0.06f));
		Text(FString::Printf(TEXT("%d.  %s"), i + 1, *O.Label), X + Pad + 18 * S, TY + 12 * S, O.bEnabled ? (bSel ? Gold : Parchment) : Dim, 1.05f);
		Buttons.Add({ FBox2D(FVector2D(X + Pad, TY), FVector2D(X + W - Pad, TY + OptH)), TEXT("Menu"), i });
		TY += OptH + 8 * S;
	}
}

void AGladiatorHUD::DrawProfile(AGladiatorGameMode* GM)
{
	const FGladiatorProfile& P = GM->Profile();
	const float CW = Canvas->ClipX, CH = Canvas->ClipY;
	const float W = FMath::Min(1300 * S, CW * 0.94f), H = FMath::Min(820 * S, CH * 0.92f);
	const float X = CW * 0.5f - W * 0.5f, Y = CH * 0.5f - H * 0.5f;
	const float Pad = 36 * S;

	Panel(0, 0, CW, CH, FLinearColor(0, 0, 0, 0.4f));
	Panel(X, Y, W, H, FLinearColor(0.06f, 0.04f, 0.025f, 0.95f));
	Panel(X, Y, W, 4 * S, Gold);

	const FString Status = P.bChampionDefeated ? TEXT("Free champion of Rome")
		: (P.FightsWon > 0 ? FString::Printf(TEXT("Slave gladiator of %s"), *GladData::LocationName(P.Location)) : TEXT("Household slave"));
	Text(P.Name, X + Pad, Y + Pad - 8 * S, Gold, 1.7f, false, true);
	Text(FString::Printf(TEXT("%s  -  age %d  -  day %d"), *Status, P.AgeWhole(), P.Day), X + Pad, Y + Pad + 46 * S, Dim, 1.0f);

	// Left column: body and attributes
	float LX = X + Pad, LY = Y + Pad + 100 * S;
	const float BW = W * 0.42f;
	Text(TEXT("Body"), LX, LY, Gold, 1.1f); LY += 36 * S;
	Bar(LX, LY, BW, 24 * S, P.Health / FMath::Max(1.f, P.EffectiveMaxHealth()), RedBar, FString::Printf(TEXT("Health %d / %d"), FMath::RoundToInt(P.Health), FMath::RoundToInt(P.EffectiveMaxHealth()))); LY += 34 * S;
	Bar(LX, LY, BW, 24 * S, P.Energy / 100.f, EnergyBar, FString::Printf(TEXT("Energy %d / 100"), FMath::RoundToInt(P.Energy))); LY += 34 * S;
	Bar(LX, LY, BW, 24 * S, P.Injury / 100.f, FLinearColor(0.5f, 0.15f, 0.4f), FString::Printf(TEXT("Injuries %d%%  (max health -%d%%)"), FMath::RoundToInt(P.Injury), FMath::RoundToInt(P.Injury / 1.5f))); LY += 52 * S;

	Text(TEXT("Attributes"), LX, LY, Gold, 1.1f); LY += 36 * S;
	auto Attr = [&](const TCHAR* Name, float V, const TCHAR* What) {
		Bar(LX, LY, BW, 24 * S, V / 60.f, FLinearColor(0.55f, 0.35f, 0.15f), FString::Printf(TEXT("%s  %.1f"), Name, V));
		Text(What, LX, LY + 27 * S, Dim, 0.75f);
		LY += 60 * S;
	};
	Attr(TEXT("Strength"), P.Strength, TEXT("damage per blow  -  farm work, lifting stones"));
	Attr(TEXT("Constitution"), P.Constitution, TEXT("health and stamina  -  hard labour, sparring"));
	Attr(TEXT("Agility"), P.Agility, TEXT("speed of attacks and rolls  -  sparring, errands"));
	Attr(TEXT("Weapon skill"), P.Skill, TEXT("critical hits, enemy reading  -  palus, sparring, bouts"));

	// Right column: career
	float RX = X + W * 0.53f, RY = Y + Pad + 100 * S;
	auto Line = [&](const FString& L, const FLinearColor& C = Parchment) { Text(L, RX, RY, C, 1.0f); RY += 32 * S; };
	Text(TEXT("Career"), RX, RY, Gold, 1.1f); RY += 36 * S;
	Line(FString::Printf(TEXT("Purse: %d denarii"), P.Denarii), Gold);
	Line(FString::Printf(TEXT("Fama (renown): %d"), P.Fama));
	Line(FString::Printf(TEXT("Arena record: %d won, %d lost"), P.FightsWon, P.FightsLost));
	Line(FString::Printf(TEXT("Spars won against the Doctore: %d"), P.SparsWon));
	Line(FString::Printf(TEXT("Chores done for the Dominus: %d"), P.TasksDone));
	RY += 12 * S;
	Text(TEXT("Gear"), RX, RY, Gold, 1.1f); RY += 36 * S;
	Line(FString::Printf(TEXT("Weapon: %s (dmg %.0f)"), *GladData::Weapons()[P.WeaponTier].Name, GladData::WeaponDamage(P.WeaponTier)));
	Line(FString::Printf(TEXT("Armour: %s (-%.0f%%)"), *GladData::Armours()[P.ArmourTier].Name, GladData::ArmourReduction(P.ArmourTier) * 100.f));
	RY += 12 * S;
	Text(TEXT("The road to Rome"), RX, RY, Gold, 1.1f); RY += 36 * S;
	const int32 LadderN = GladData::Ladder(P.Location).Num();
	Line(FString::Printf(TEXT("%s arena: %d / %d bouts won"), *GladData::LocationName(P.Location), FMath::Min(P.ArenaRank, LadderN), LadderN));
	Line(FString::Printf(TEXT("Fighting age here: %d"), GladData::MinFightAge(P.Location)));
	for (const FString& L : Wrap(GM->NextOpponentSummary(), W * 0.43f, 1.0f))
	{
		Line(L, Dim);
	}

	Text(TEXT("Tab / Esc / tap to close"), X + W - Pad, Y + H - 40 * S, Dim, 0.85f, false);
	Buttons.Add({ FBox2D(FVector2D(0, 0), FVector2D(CW, CH)), TEXT("CloseProfile"), INDEX_NONE });
}

// ---------------------------------------------------------------------------------------------
// Touch controls
// ---------------------------------------------------------------------------------------------

void AGladiatorHUD::TouchButton(FName Id, const FString& Label, float CX, float CY, float Size, bool bHeld)
{
	const float H = Size * 0.5f;
	Panel(CX - H, CY - H, Size, Size, bHeld ? FLinearColor(0.6f, 0.2f, 0.1f, 0.7f) : FLinearColor(0, 0, 0, 0.4f));
	Panel(CX - H, CY - H, Size, 3 * S, FLinearColor(1.f, 0.78f, 0.3f, 0.6f));
	Text(Label, CX, CY - 12 * S, Parchment, 0.95f, true);
	Buttons.Add({ FBox2D(FVector2D(CX - H, CY - H), FVector2D(CX + H, CY + H)), Id, INDEX_NONE });
}

void AGladiatorHUD::DrawTouchControls(AGladiatorGameMode* GM, APlayerGladiator* P)
{
	AGladiatorPlayerController* PC = Cast<AGladiatorPlayerController>(PlayerOwner);
	if (!PC || !PC->UsesTouchUI()) return;

	auto Held = [this](FName Id) {
		for (int32 i = 0; i < 10; ++i) if (HeldButton[i] == Id) return true;
		return false;
	};

	const float CW = Canvas->ClipX, CH = Canvas->ClipY;
	if (P->IsArmed())
	{
		TouchButton(TEXT("Attack"), TEXT("Cut"), CW - 150 * S, CH - 170 * S, 170 * S, Held(TEXT("Attack")));
		TouchButton(TEXT("Heavy"), TEXT("Heavy"), CW - 340 * S, CH - 110 * S, 130 * S, Held(TEXT("Heavy")));
		TouchButton(TEXT("Block"), TEXT("Shield"), CW - 150 * S, CH - 370 * S, 130 * S, Held(TEXT("Block")));
		TouchButton(TEXT("Dodge"), TEXT("Roll"), CW - 330 * S, CH - 280 * S, 120 * S, Held(TEXT("Dodge")));
		TouchButton(TEXT("Lock"), TEXT("Lock"), CW - 300 * S, CH - 430 * S, 90 * S, Held(TEXT("Lock")));
	}
	else
	{
		TouchButton(TEXT("Sprint"), TEXT("Run"), CW - 150 * S, CH - 170 * S, 150 * S, Held(TEXT("Sprint")));
	}
	if (P->GetFocusInteractable() && GM->GetFightPhase() == EFightPhase::None)
	{
		TouchButton(TEXT("Use"), TEXT("USE"), CW - 520 * S, CH - 140 * S, 140 * S, Held(TEXT("Use")));
	}
	TouchButton(TEXT("Menu"), TEXT("Menu"), CW - 70 * S, 60 * S, 90 * S, false);
	TouchButton(TEXT("Profile"), TEXT("Self"), CW - 175 * S, 60 * S, 90 * S, false);
	TouchButton(TEXT("View"), TEXT("View"), CW - 280 * S, 60 * S, 90 * S, false);
}

void AGladiatorHUD::HandlePointer(AGladiatorGameMode* GM, APlayerGladiator* P)
{
	APlayerController* PC = PlayerOwner;
	if (!PC) return;

	auto Press = [&](const FButton* B) -> FName {
		if (!B) return NAME_None;
		if (B->Id == TEXT("Menu") && B->MenuIndex != INDEX_NONE)
		{
			GM->MenuChoose(B->MenuIndex);
			return NAME_None;
		}
		if (B->Id == TEXT("CloseProfile"))
		{
			GM->ToggleProfile();
			return NAME_None;
		}
		if (P) P->TouchButton(B->Id, true);
		return B->Id;
	};

	// Mouse (desktop): only menus are clickable; in play, the mouse buttons attack.
	const bool bMenuUp = GM->GetFlow() != EGameFlow::Playing;
	float MX = 0, MY = 0;
	const bool bMouseDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	if (bMenuUp && bMouseDown && !bMouseWasDown && PC->GetMousePosition(MX, MY))
	{
		Press(HitTest(FVector2D(MX, MY)));
	}
	bMouseWasDown = bMouseDown;

	// Touch: buttons, plus drag on the right half of the screen to look around.
	for (int32 i = 0; i < 10; ++i)
	{
		float TX = 0, TY = 0;
		bool bDown = false;
		PC->GetInputTouchState(static_cast<ETouchIndex::Type>(i), TX, TY, bDown);
		const FVector2D Pos(TX, TY);

		if (bDown && !bWasDown[i])
		{
			HeldButton[i] = Press(HitTest(Pos));
			bLookDrag[i] = HeldButton[i].IsNone() && !bMenuUp && TX > Canvas->ClipX * 0.4f;
			LastTouch[i] = Pos;
		}
		else if (bDown && bLookDrag[i] && P && !bMenuUp)
		{
			const FVector2D D = Pos - LastTouch[i];
			P->AddControllerYawInput(D.X * 0.12f);
			P->AddControllerPitchInput(D.Y * 0.08f);
			LastTouch[i] = Pos;
		}
		else if (!bDown && bWasDown[i])
		{
			if (!HeldButton[i].IsNone() && P)
			{
				P->TouchButton(HeldButton[i], false);
			}
			HeldButton[i] = NAME_None;
			bLookDrag[i] = false;
		}
		bWasDown[i] = bDown;
	}
}

void AGladiatorHUD::DrawFloatTexts()
{
	const UGladFXSubsystem* FX = UGladFXSubsystem::Get(this);
	if (!FX) return;
	for (const FGladFloatText& T : FX->GetFloatTexts())
	{
		const FVector Sc = Project(T.WorldPos, false);
		if (Sc.Z <= 0.f) continue;
		const float U = T.Age / T.Life;
		// Pop in, hold, fade out.
		const float Pop = U < 0.12f ? FMath::Lerp(1.6f, 1.f, U / 0.12f) : 1.f;
		FLinearColor C = T.Colour;
		C.A = U > 0.6f ? 1.f - (U - 0.6f) / 0.4f : 1.f;
		Text(T.Text, Sc.X, Sc.Y, C, 1.5f * Pop, true, true);
	}
}
