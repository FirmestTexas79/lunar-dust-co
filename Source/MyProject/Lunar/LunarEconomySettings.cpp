#include "Lunar/LunarEconomySettings.h"

ULunarEconomySettings::ULunarEconomySettings()
{
	using E = ELunarUpgradeEffect;
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, double Base, double Growth, double Effect, E Type, int32 Tab, int32 Col, int32 Tier, const TCHAR* Requires, int32 MaxLevel)
	{
		FLunarUpgradeDef& U = Upgrades.AddDefaulted_GetRef();
		U.Id = FName(Id);
		U.DisplayName = Name;
		U.BaseCost = Base;
		U.CostGrowth = Growth;
		U.EffectPerLevel = Effect;
		U.Effect = Type;
		U.Branch = Tab;
		U.Column = Col;
		U.Tier = Tier;
		U.Requires = FName(Requires);
		U.MaxLevel = MaxLevel;
	};

	// Skill tree: tabs 0 Postava, 1 Automatizace, 2 Z\u00e1kladna; Tier = layer (row). MaxLevel 1 = one-time unlock, 0 = unlimited.
	// First balance draft, see Lunar_Dust_ekonomika.xlsx.
	Add(TEXT("vac"), TEXT("S\u00edla vysava\u010de"), 10.0, 1.15, 1.0, E::ManualPower, 0, 0, 0, TEXT(""), 0);
	Add(TEXT("sieve"), TEXT("Jemn\u011bj\u0161\u00ed s\u00edto"), 300.0, 1.0, 0.25, E::Multiplier, 0, 0, 1, TEXT("vac"), 1); // ponytail: later also unlocks rarer finds in the dust
	Add(TEXT("turbo"), TEXT("Turbo hubice"), 800.0, 1.3, 3.0, E::ManualPower, 0, 0, 2, TEXT("sieve"), 5);
	Add(TEXT("pack"), TEXT("V\u011bt\u0161\u00ed batoh"), 150.0, 1.4, 50.0, E::Capacity, 0, 1, 0, TEXT(""), 0);
	Add(TEXT("stretcher"), TEXT("No\u0161\u00edtka"), 1200.0, 1.0, 200.0, E::Capacity, 0, 1, 1, TEXT("pack"), 1);
	Add(TEXT("container"), TEXT("P\u0159epravn\u00ed kontejner"), 6000.0, 1.0, 500.0, E::Capacity, 0, 1, 2, TEXT("stretcher"), 1);
	Add(TEXT("drill"), TEXT("Ru\u010dn\u00ed vrta\u010dka (Q)"), 250.0, 1.0, 0.0, E::DrillSize, 0, 2, 0, TEXT(""), 1);
	Add(TEXT("bit"), TEXT("\u0160ir\u0161\u00ed vrt\u00e1k"), 500.0, 1.6, 2.0, E::DrillSize, 0, 2, 1, TEXT("drill"), 6);
	Add(TEXT("drone"), TEXT("Mini dron"), 40.0, 1.15, 0.5, E::AutoIncome, 1, 0, 0, TEXT(""), 0);
	Add(TEXT("robot"), TEXT("\u010cist\u00edc\u00ed robot"), 500.0, 1.14, 5.0, E::AutoIncome, 1, 0, 1, TEXT("drone"), 0);
	Add(TEXT("clean"), TEXT("Autonomn\u00ed \u010disti\u010d"), 6000.0, 1.13, 50.0, E::AutoIncome, 1, 0, 2, TEXT("robot"), 0);
	Add(TEXT("solar"), TEXT("Sol\u00e1rn\u00ed panely"), 2500.0, 1.0, 3.0, E::AutoIncome, 1, 1, 1, TEXT("drone"), 1);
	Add(TEXT("filter"), TEXT("Efektivn\u00ed filtry"), 400.0, 1.6, 0.10, E::Multiplier, 2, 0, 0, TEXT(""), 0);
	Add(TEXT("rocket"), TEXT("V\u011bt\u0161\u00ed raketa (depo)"), 1500.0, 3.0, 200.0, E::Capacity, 2, 1, 0, TEXT(""), 2); // each level: bigger rocket, +200 backpack (more load per trip home)
	Add(TEXT("route"), TEXT("Optimalizace tras"), 3000.0, 1.0, 0.5, E::Multiplier, 2, 0, 1, TEXT("filter"), 1);
	// výbava (tab Základna, sloupec 2): láhev kyslíku +50 % výdrže za úroveň, baterka +60 % výdrže a jasnější za úroveň
	Add(TEXT("o2tank"), TEXT("Větší láhev kyslíku"), 600.0, 2.0, 0.5, E::Gear, 2, 2, 0, TEXT(""), 3);
	Add(TEXT("battery"), TEXT("Lepší baterka"), 400.0, 1.8, 0.6, E::Gear, 2, 2, 1, TEXT(""), 3);

	// Obrana (tab 3): turrets and base integrity for the night waves.
	Add(TEXT("turret"), TEXT("Obrann\u00e1 v\u011b\u017e"), 200.0, 1.8, 1.0, E::TurretCount, 3, 0, 0, TEXT(""), 4);
	Add(TEXT("wall"), TEXT("Zpevn\u011bn\u00e1 z\u00e1kladna"), 250.0, 1.5, 50.0, E::BaseHealth, 3, 1, 0, TEXT(""), 5);
	Add(TEXT("tdmg"), TEXT("Siln\u011bj\u0161\u00ed n\u00e1boje"), 400.0, 1.5, 6.0, E::TurretDamage, 3, 0, 1, TEXT("turret"), 5);
	Add(TEXT("bunker"), TEXT("Opevn\u011bn\u00ed"), 1500.0, 1.0, 150.0, E::BaseHealth, 3, 1, 1, TEXT("wall"), 1);

	// Gates: Layer II and Layer III.
	TierGates.Add({ 500.0, 200.0 });
	TierGates.Add({ 5000.0, 2000.0 });

	// Blueprint children are optional: the C++ class is used when the asset does not exist yet.
	EventDirectorClass = TSoftClassPtr<AEventDirector>(FSoftObjectPath(TEXT("/Game/Blueprints/BP_EventDirector.BP_EventDirector_C")));
	DayNightDirectorClass = TSoftClassPtr<ADayNightDirector>(FSoftObjectPath(TEXT("/Game/Blueprints/BP_DayNight.BP_DayNight_C")));
}