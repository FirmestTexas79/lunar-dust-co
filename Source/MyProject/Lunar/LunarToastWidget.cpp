#include "Lunar/LunarToastWidget.h"

UClass* ULunarToastWidget::BlueprintClass()
{
	static TWeakObjectPtr<UClass> Cached; static bool bTried = false;
	if (!bTried) { bTried = true; Cached = LoadClass<ULunarToastWidget>(nullptr, TEXT("/Game/UI/WBP_AchievementToast.WBP_AchievementToast_C")); }
	return Cached.Get();
}
