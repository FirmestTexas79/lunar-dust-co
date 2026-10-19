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
	return true;
}
#endif
