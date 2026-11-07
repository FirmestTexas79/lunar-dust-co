#include "Misc/AutomationTest.h"
#include "Lunar/LunarTypes.h"

#if WITH_DEV_AUTOMATION_TESTS
// Run in editor: Tools > Session Frontend > Automation > "LunarDust.Economy".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLunarEconomyMathTest, "LunarDust.Economy.Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLunarEconomyMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("level 0 costs base"), LunarEconomy::CostOfNextLevel(10.0, 1.15, 0), 10.0);
	TestNearlyEqual(TEXT("level 1 grows by factor"), LunarEconomy::CostOfNextLevel(10.0, 1.15, 1), 11.5);
	TestEqual(TEXT("income capped by zones"), LunarEconomy::CapIncome(100.0, 20.0), 20.0);
	TestEqual(TEXT("income below cap untouched"), LunarEconomy::CapIncome(5.0, 20.0), 5.0);
	TestEqual(TEXT("dust settles up to max"), LunarEconomy::StepDust(100.0, 100.0, 10.0, 0.25, 0.0, 1.0), 100.0);
	TestEqual(TEXT("consumption balanced by settling"), LunarEconomy::StepDust(50.0, 100.0, 10.0, 0.25, 5.0, 2.0), 50.0);
	TestEqual(TEXT("dust never below zero"), LunarEconomy::StepDust(1.0, 100.0, 10.0, 0.25, 5.0, 1.0), 0.0);
	TestFalse(TEXT("unlimited node never maxed"), LunarEconomy::IsMaxed(0, 99));
	TestFalse(TEXT("one-time node open before purchase"), LunarEconomy::IsMaxed(1, 0));
	TestTrue(TEXT("one-time node maxed after purchase"), LunarEconomy::IsMaxed(1, 1));
	TestTrue(TEXT("multi-level node maxed at its limit"), LunarEconomy::IsMaxed(5, 5));
	TestEqual(TEXT("first wave has 4 enemies"), LunarWaves::WaveCount(1), 4);
	TestEqual(TEXT("wave grows by 2 per day"), LunarWaves::WaveCount(5), 12);
	TestEqual(TEXT("wave is capped"), LunarWaves::WaveCount(500), 40);
	TestEqual(TEXT("enemies get tougher"), LunarWaves::EnemyHealth(3), 46.f);
	TestEqual(TEXT("enemy speed is capped"), LunarWaves::EnemySpeed(500), 300.f);
	return true;
}
#endif
