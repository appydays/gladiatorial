#include "GladiatorTypes.h"

namespace
{
	FTaskDef MakeTask(const TCHAR* Id, const TCHAR* Title, EGLocation Loc,
		std::initializer_list<TPair<const TCHAR*, const TCHAR*>> Steps,
		int32 Reward, float Hours, float Energy, float Str, float Con, float Agi)
	{
		FTaskDef T;
		T.Id = FName(Id);
		T.Title = Title;
		T.Location = Loc;
		for (const TPair<const TCHAR*, const TCHAR*>& S : Steps)
		{
			T.Steps.Add(FName(S.Key));
			T.StepText.Add(S.Value);
		}
		T.Reward = Reward;
		T.Hours = Hours;
		T.Energy = Energy;
		T.Str = Str;
		T.Con = Con;
		T.Agi = Agi;
		return T;
	}

	FOpponentDef MakeFoe(const TCHAR* Name, EFighterStyle Style, float Str, float Con, float Agi, float Skill,
		int32 Weapon, int32 Armour, int32 Prize, int32 Fama, FLinearColor Colour, const TCHAR* Taunt)
	{
		FOpponentDef F;
		F.Name = Name;
		F.Style = Style;
		F.Str = Str; F.Con = Con; F.Agi = Agi; F.Skill = Skill;
		F.WeaponTier = Weapon; F.ArmourTier = Armour;
		F.Prize = Prize; F.Fama = Fama;
		F.Colour = Colour;
		F.Taunt = Taunt;
		return F;
	}
}

namespace GladData
{
	const TArray<FTaskDef>& Tasks()
	{
		static const TArray<FTaskDef> All = {
			// ---- Village: the villa rustica and its farm ----
			MakeTask(TEXT("v_market"), TEXT("Shopping at the market"), EGLocation::Village,
				{ {TEXT("Market"), TEXT("Buy bread, oil and garum at the market stalls")}, {TEXT("Kitchen"), TEXT("Bring the shopping to the villa kitchen")} },
				2, 1.5f, 10.f, 0.f, 0.3f, 0.1f),
			MakeTask(TEXT("v_school"), TEXT("Take the children to school"), EGLocation::Village,
				{ {TEXT("Atrium"), TEXT("Collect the master's children in the atrium")}, {TEXT("School"), TEXT("Walk them safely to the schoolmaster")}, {TEXT("Atrium"), TEXT("Report back to the villa")} },
				2, 2.f, 12.f, 0.f, 0.4f, 0.2f),
			MakeTask(TEXT("v_harvest"), TEXT("Bring in the harvest"), EGLocation::Village,
				{ {TEXT("Field"), TEXT("Cut and bundle wheat in the fields")}, {TEXT("Granary"), TEXT("Carry the sheaves to the granary")} },
				3, 3.f, 25.f, 0.8f, 0.4f, 0.f),
			MakeTask(TEXT("v_water"), TEXT("Fetch water"), EGLocation::Village,
				{ {TEXT("Well"), TEXT("Fill the amphorae at the well")}, {TEXT("Kitchen"), TEXT("Carry them to the kitchen")}, {TEXT("Well"), TEXT("Go back for a second load")}, {TEXT("Kitchen"), TEXT("Deliver the second load")} },
				2, 1.5f, 15.f, 0.4f, 0.4f, 0.f),
			MakeTask(TEXT("v_wood"), TEXT("Chop firewood"), EGLocation::Village,
				{ {TEXT("Woodpile"), TEXT("Split logs at the woodpile")}, {TEXT("Kitchen"), TEXT("Stack the firewood by the kitchen hearth")} },
				2, 1.5f, 15.f, 0.6f, 0.1f, 0.f),
			MakeTask(TEXT("v_stable"), TEXT("Tend the horses"), EGLocation::Village,
				{ {TEXT("Stable"), TEXT("Muck out the stable")}, {TEXT("Granary"), TEXT("Fetch fresh straw and oats")}, {TEXT("Stable"), TEXT("Feed and groom the horses")} },
				2, 2.f, 14.f, 0.3f, 0.2f, 0.3f),
			MakeTask(TEXT("v_wine"), TEXT("Deliver wine to the taberna"), EGLocation::Village,
				{ {TEXT("Cellar"), TEXT("Load amphorae of wine in the villa cellar")}, {TEXT("TabernaDoor"), TEXT("Deliver them to the taberna in the village")} },
				3, 1.5f, 12.f, 0.3f, 0.3f, 0.f),

			// ---- Town: a domus in Capua ----
			MakeTask(TEXT("t_bread"), TEXT("Fetch bread from the bakery"), EGLocation::Town,
				{ {TEXT("Bakery"), TEXT("Collect loaves at the pistrinum")}, {TEXT("Kitchen"), TEXT("Bring them to the domus kitchen")} },
				4, 1.f, 8.f, 0.f, 0.2f, 0.1f),
			MakeTask(TEXT("t_baths"), TEXT("Escort the domina to the baths"), EGLocation::Town,
				{ {TEXT("Atrium"), TEXT("Meet the domina in the atrium")}, {TEXT("Baths"), TEXT("Escort her through the streets to the thermae")}, {TEXT("Atrium"), TEXT("Return to the domus")} },
				5, 2.f, 10.f, 0.f, 0.3f, 0.3f),
			MakeTask(TEXT("t_temple"), TEXT("Make an offering"), EGLocation::Town,
				{ {TEXT("Market"), TEXT("Buy incense and a cake at the market")}, {TEXT("Temple"), TEXT("Leave the offering at the temple")} },
				4, 1.5f, 8.f, 0.f, 0.2f, 0.f),
			MakeTask(TEXT("t_forum"), TEXT("Carry letters to the forum"), EGLocation::Town,
				{ {TEXT("Atrium"), TEXT("Collect sealed tablets from the dominus")}, {TEXT("Forum"), TEXT("Deliver them to the magistrate at the forum")} },
				5, 1.5f, 8.f, 0.f, 0.2f, 0.2f),
			MakeTask(TEXT("t_school"), TEXT("Take the children to the grammaticus"), EGLocation::Town,
				{ {TEXT("Atrium"), TEXT("Collect the children")}, {TEXT("School"), TEXT("Walk them to the grammaticus")}, {TEXT("Atrium"), TEXT("Return to the domus")} },
				4, 2.f, 10.f, 0.f, 0.3f, 0.2f),
			MakeTask(TEXT("t_water"), TEXT("Carry water from the fountain"), EGLocation::Town,
				{ {TEXT("Well"), TEXT("Fill the jars at the public fountain")}, {TEXT("Kitchen"), TEXT("Carry them to the kitchen")} },
				3, 1.f, 12.f, 0.4f, 0.3f, 0.f),

			// ---- Rome ----
			MakeTask(TEXT("r_spices"), TEXT("Buy spices at the emporium"), EGLocation::Rome,
				{ {TEXT("Market"), TEXT("Haggle for pepper and saffron at the market")}, {TEXT("Kitchen"), TEXT("Bring them to the kitchen")} },
				8, 1.5f, 8.f, 0.f, 0.2f, 0.1f),
			MakeTask(TEXT("r_senator"), TEXT("A letter for a senator"), EGLocation::Rome,
				{ {TEXT("Atrium"), TEXT("Take the letter from the dominus")}, {TEXT("Forum"), TEXT("Deliver it to the senator at the Forum")} },
				10, 1.5f, 8.f, 0.f, 0.2f, 0.2f),
			MakeTask(TEXT("r_jupiter"), TEXT("Offering to Jupiter"), EGLocation::Rome,
				{ {TEXT("Market"), TEXT("Buy a white dove and incense")}, {TEXT("Temple"), TEXT("Offer them at the temple of Jupiter")} },
				8, 1.5f, 8.f, 0.f, 0.2f, 0.f),
			MakeTask(TEXT("r_baths"), TEXT("Attend the dominus at the baths"), EGLocation::Rome,
				{ {TEXT("Atrium"), TEXT("Gather towels, oil and strigil")}, {TEXT("Baths"), TEXT("Attend the dominus at the thermae")}, {TEXT("Atrium"), TEXT("Return home")} },
				10, 2.f, 10.f, 0.1f, 0.3f, 0.1f),
			MakeTask(TEXT("r_bread"), TEXT("Bread for the household"), EGLocation::Rome,
				{ {TEXT("Bakery"), TEXT("Collect the loaves from the bakery")}, {TEXT("Kitchen"), TEXT("Deliver them to the kitchen")} },
				6, 1.f, 8.f, 0.f, 0.2f, 0.1f),
		};
		return All;
	}

	const FTaskDef* FindTask(FName Id)
	{
		return Tasks().FindByPredicate([Id](const FTaskDef& T) { return T.Id == Id; });
	}

	const TArray<FOpponentDef>& Ladder(EGLocation Location)
	{
		static const TArray<FOpponentDef> Village = {
			MakeFoe(TEXT("Brennus the Woodcutter"), EFighterStyle::Tiro, 10, 10, 8, 5, 0, 0, 15, 5, FLinearColor(0.45f, 0.3f, 0.15f), TEXT("Go back to your goats, slave!")),
			MakeFoe(TEXT("Marcus Pullus"), EFighterStyle::Tiro, 13, 12, 11, 9, 0, 1, 25, 8, FLinearColor(0.2f, 0.35f, 0.6f), TEXT("The village will laugh at you.")),
			MakeFoe(TEXT("Gaius the Ox"), EFighterStyle::Murmillo, 18, 18, 8, 14, 1, 1, 50, 15, FLinearColor(0.6f, 0.1f, 0.1f), TEXT("No one leaves this village while I stand.")),
		};
		static const TArray<FOpponentDef> Town = {
			MakeFoe(TEXT("Dacus"), EFighterStyle::Thraex, 18, 16, 16, 18, 1, 1, 60, 10, FLinearColor(0.15f, 0.45f, 0.2f), TEXT("In Dacia we eat boys like you.")),
			MakeFoe(TEXT("Nereus of the Net"), EFighterStyle::Retiarius, 16, 15, 22, 22, 1, 0, 80, 12, FLinearColor(0.1f, 0.4f, 0.7f), TEXT("Little fish, swim into my net.")),
			MakeFoe(TEXT("Sabinus the Butcher"), EFighterStyle::Secutor, 24, 22, 14, 26, 2, 2, 100, 15, FLinearColor(0.5f, 0.05f, 0.05f), TEXT("I will carve you like a pig.")),
			MakeFoe(TEXT("Ursus of Capua"), EFighterStyle::Murmillo, 28, 28, 14, 30, 2, 2, 150, 25, FLinearColor(0.35f, 0.2f, 0.05f), TEXT("Capua is mine. Rome will never hear your name.")),
		};
		static const TArray<FOpponentDef> Rome = {
			MakeFoe(TEXT("Draco the Thracian"), EFighterStyle::Thraex, 30, 28, 24, 34, 2, 2, 200, 15, FLinearColor(0.3f, 0.1f, 0.4f), TEXT("Rome has seen a hundred like you die.")),
			MakeFoe(TEXT("Phoebus"), EFighterStyle::Retiarius, 28, 26, 32, 38, 2, 1, 250, 18, FLinearColor(0.85f, 0.7f, 0.1f), TEXT("The crowd loves me. They will cheer your death.")),
			MakeFoe(TEXT("Atrox"), EFighterStyle::Hoplomachus, 36, 34, 22, 42, 3, 3, 350, 22, FLinearColor(0.15f, 0.15f, 0.15f), TEXT("...")),
			MakeFoe(TEXT("Tigris, Lion of the Empire"), EFighterStyle::Champion, 45, 45, 30, 55, 3, 3, 1000, 50, FLinearColor(0.9f, 0.45f, 0.05f), TEXT("Sixty-four fights. Sixty-four graves. You will be sixty-five.")),
		};
		switch (Location)
		{
		case EGLocation::Town: return Town;
		case EGLocation::Rome: return Rome;
		default: return Village;
		}
	}

	const TArray<FGearDef>& Weapons()
	{
		static const TArray<FGearDef> W = {
			{ TEXT("Worn gladius"), 0 },
			{ TEXT("Iron gladius"), 40 },
			{ TEXT("Fine Pompeii gladius"), 150 },
			{ TEXT("Damascened spatha"), 400 },
		};
		return W;
	}

	const TArray<FGearDef>& Armours()
	{
		static const TArray<FGearDef> A = {
			{ TEXT("Linen wraps"), 0 },
			{ TEXT("Leather manica and greave"), 35 },
			{ TEXT("Bronze galea and manica"), 130 },
			{ TEXT("Masterwork bronze panoply"), 350 },
		};
		return A;
	}

	FString LocationName(EGLocation Location)
	{
		switch (Location)
		{
		case EGLocation::Town: return TEXT("Capua");
		case EGLocation::Rome: return TEXT("Roma");
		default: return TEXT("Vicus Silvanus");
		}
	}

	FString StyleName(EFighterStyle Style)
	{
		switch (Style)
		{
		case EFighterStyle::Slave: return TEXT("Servus");
		case EFighterStyle::Tiro: return TEXT("Tiro");
		case EFighterStyle::Murmillo: return TEXT("Murmillo");
		case EFighterStyle::Thraex: return TEXT("Thraex");
		case EFighterStyle::Retiarius: return TEXT("Retiarius");
		case EFighterStyle::Secutor: return TEXT("Secutor");
		case EFighterStyle::Hoplomachus: return TEXT("Hoplomachus");
		case EFighterStyle::Champion: return TEXT("Primus Palus");
		}
		return TEXT("");
	}

	int32 MinFightAge(EGLocation Location)
	{
		switch (Location)
		{
		case EGLocation::Town: return 18;
		case EGLocation::Rome: return 20;
		default: return 16;
		}
	}

	int32 MedicusFee(EGLocation Location)
	{
		switch (Location)
		{
		case EGLocation::Town: return 15;
		case EGLocation::Rome: return 30;
		default: return 6;
		}
	}

	float WeaponDamage(int32 Tier)
	{
		return 9.f + 4.f * FMath::Clamp(Tier, 0, 3);
	}

	float ArmourReduction(int32 Tier)
	{
		return 0.1f * FMath::Clamp(Tier, 0, 3);
	}

	float Diminish(float Current)
	{
		return FMath::Max(0.08f, 1.f - Current / 70.f);
	}
}
