#include "Lunar/LunarHUD.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Lunar/DustZone.h"
#include "EngineUtils.h"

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
	Line(FString::Printf(TEXT("Dust supply cap: %.0f / s"), Eco->GetZoneCapacity()), FLinearColor::Gray, 0.8f);
	Y += 10.f;

	int32 Key = 1;
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		const double Cost = Eco->GetNextCost(U.Id);
		const bool bAfford = Eco->GetCredits() >= Cost;
		Line(FString::Printf(TEXT("[%d] %s  lvl %d  -  %.0f"), Key++, *U.DisplayName, Eco->GetLevel(U.Id), Cost),
			bAfford ? FLinearColor::Green : FLinearColor::Gray, 0.8f);
	}
	for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
	{
		const FVector2D S = [&]{ FVector P = Project(Z->GetActorLocation() + FVector(0, 0, 120)); return FVector2D(P.X, P.Y); }();
		if (Project(Z->GetActorLocation()).Z <= 0.f) { continue; } // behind the camera
		const FString Label = Z->bUnlocked ? FString::Printf(TEXT("%s - dust %.0f%%"), *Z->ZoneName, 100.0 * Z->Dust / Z->MaxDust())
			: FString::Printf(TEXT("%s - [E] unlock %.0f (+%.0f/s)"), *Z->ZoneName, Z->UnlockCost, Z->Capacity);
		DrawText(Label, Z->bUnlocked ? FLinearColor::Green : FLinearColor::Yellow, S.X, S.Y, GEngine->GetLargeFont(), 0.7f);
	}
	Line(TEXT("Hold LMB to vacuum"), FLinearColor::Gray, 0.7f);
}
