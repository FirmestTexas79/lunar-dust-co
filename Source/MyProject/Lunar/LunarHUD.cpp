#include "Lunar/LunarHUD.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void ALunarHUD::DrawHUD()
{
	Super::DrawHUD();
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || !GEngine)
	{
		return;
	}

	float Y = 20.f;
	auto Line = [&](const FString& Text, const FLinearColor& Color, float Scale)
	{
		DrawText(Text, Color, 20.f, Y, GEngine->GetLargeFont(), Scale);
		Y += 28.f * Scale;
	};

	Line(FString::Printf(TEXT("Credits: %.0f"), Eco->GetCredits()), FLinearColor::White, 1.5f);
	Line(FString::Printf(TEXT("Income: %.2f / s"), Eco->GetIncomePerSecond()), FLinearColor::Yellow, 1.f);
	Y += 10.f;

	int32 Key = 1;
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		const double Cost = Eco->GetNextCost(U.Id);
		const bool bAfford = Eco->GetCredits() >= Cost;
		Line(FString::Printf(TEXT("[%d] %s  lvl %d  -  %.0f"), Key++, *U.DisplayName, Eco->GetLevel(U.Id), Cost),
			bAfford ? FLinearColor::Green : FLinearColor::Gray, 0.8f);
	}
	Line(TEXT("Hold LMB to vacuum"), FLinearColor::Gray, 0.7f);
}
