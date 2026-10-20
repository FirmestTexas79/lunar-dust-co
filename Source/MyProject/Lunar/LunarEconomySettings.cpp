#include "Lunar/LunarEconomySettings.h"

ULunarEconomySettings::ULunarEconomySettings()
{
	using E = ELunarUpgradeEffect;
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, double Base, double Growth, double Effect, E Type, int32 Branch, int32 Tier, const TCHAR* Requires, int32 MaxLevel)
	{
		FLunarUpgradeDef& U = Upgrades.AddDefaulted_GetRef();
		U.Id = FName(Id);
		U.DisplayName = Name;
		U.BaseCost = Base;
		U.CostGrowth = Growth;
		U.EffectPerLevel = Effect;
		U.Effect = Type;
		U.Branch = Branch;
		U.Tier = Tier;
		U.Requires = FName(Requires);
		U.MaxLevel = MaxLevel;
	};

	// Skill tree: 4 branches (columns) x 3 tiers (rows). MaxLevel 1 = one-time unlock, 0 = unlimited.
	// First balance draft, see Lunar_Dust_ekonomika.xlsx.
	// Vys\u00e1v\u00e1n\u00ed
	Add(TEXT("vac"), TEXT("S\u00edla vysava\u010de"), 10.0, 1.15, 1.0, E::ManualPower, 0, 0, TEXT(""), 0);
	Add(TEXT("sieve"), TEXT("Jemn\u011bj\u0161\u00ed s\u00edto"), 300.0, 1.0, 0.25, E::Multiplier, 0, 1, TEXT("vac"), 1); // ponytail: later also unlocks rarer finds in the dust
	Add(TEXT("turbo"), TEXT("Turbo hubice"), 800.0, 1.3, 3.0, E::ManualPower, 0, 2, TEXT("sieve"), 5);
	// Automatizace
	Add(TEXT("drone"), TEXT("Mini dron"), 40.0, 1.15, 0.5, E::AutoIncome, 1, 0, TEXT(""), 0);
	Add(TEXT("robot"), TEXT("\u010cist\u00edc\u00ed robot"), 500.0, 1.14, 5.0, E::AutoIncome, 1, 1, TEXT("drone"), 0);
	Add(TEXT("clean"), TEXT("Autonomn\u00ed \u010disti\u010d"), 6000.0, 1.13, 50.0, E::AutoIncome, 1, 2, TEXT("robot"), 0);
	// Batoh
	Add(TEXT("pack"), TEXT("V\u011bt\u0161\u00ed batoh"), 150.0, 1.4, 50.0, E::Capacity, 2, 0, TEXT(""), 0);
	Add(TEXT("stretcher"), TEXT("No\u0161\u00edtka"), 1200.0, 1.0, 200.0, E::Capacity, 2, 1, TEXT("pack"), 1);
	Add(TEXT("container"), TEXT("P\u0159epravn\u00ed kontejner"), 6000.0, 1.0, 500.0, E::Capacity, 2, 2, TEXT("stretcher"), 1);
	// Efektivita
	Add(TEXT("filter"), TEXT("Efektivn\u00ed filtry"), 400.0, 1.6, 0.10, E::Multiplier, 3, 0, TEXT(""), 0);
	Add(TEXT("solar"), TEXT("Sol\u00e1rn\u00ed panely"), 2500.0, 1.0, 3.0, E::AutoIncome, 3, 1, TEXT("filter"), 1);
	Add(TEXT("route"), TEXT("Optimalizace tras"), 12000.0, 1.0, 0.5, E::Multiplier, 3, 2, TEXT("solar"), 1);
}