#include "Lunar/LunarEconomySettings.h"

ULunarEconomySettings::ULunarEconomySettings()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, double Base, double Growth, double Effect, ELunarUpgradeEffect Type)
	{
		FLunarUpgradeDef& U = Upgrades.AddDefaulted_GetRef();
		U.Id = FName(Id);
		U.DisplayName = Name;
		U.BaseCost = Base;
		U.CostGrowth = Growth;
		U.EffectPerLevel = Effect;
		U.Effect = Type;
	};

	// First balance draft, see Lunar_Dust_ekonomika.xlsx.
	Add(TEXT("vac"), TEXT("Vacuum power"), 10.0, 1.15, 1.0, ELunarUpgradeEffect::ManualPower);
	Add(TEXT("drone"), TEXT("Mini drone"), 40.0, 1.15, 0.5, ELunarUpgradeEffect::AutoIncome);
	Add(TEXT("robot"), TEXT("Cleaning robot"), 500.0, 1.14, 5.0, ELunarUpgradeEffect::AutoIncome);
	Add(TEXT("clean"), TEXT("Autonomous cleaner"), 6000.0, 1.13, 50.0, ELunarUpgradeEffect::AutoIncome);
	Add(TEXT("pack"), TEXT("Bigger backpack"), 150.0, 1.4, 50.0, ELunarUpgradeEffect::Capacity);
	Add(TEXT("filter"), TEXT("Efficient filters"), 400.0, 1.6, 0.10, ELunarUpgradeEffect::Multiplier);
}
