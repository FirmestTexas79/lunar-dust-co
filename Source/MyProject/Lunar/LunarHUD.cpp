#include "Lunar/LunarHUD.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Lunar/DustZone.h"
#include "Lunar/DustDepot.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

// Layout is authored for a 1280x720 canvas (see the shop UI design) and scaled by canvas height.
// ponytail: hand-drawn HUD with mouse hit-testing in DrawHUD; move to UMG when the UI needs art or animation.
void ALunarHUD::DrawHUD()
{
	Super::DrawHUD();
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetOwningPlayerController();
	if (!Eco || !PC || !GEngine || !Canvas)
	{
		return;
	}

	const float S = Canvas->SizeY / 720.f;
	UFont* Font = GEngine->GetLargeFont();
	const FLinearColor Panel(0.11f, 0.11f, 0.13f), Row(0.15f, 0.15f, 0.18f), Light(0.91f, 0.91f, 0.93f),
		Dim(0.66f, 0.66f, 0.70f), Orange(0.95f, 0.55f, 0.11f), Blue(0.23f, 0.56f, 0.86f), Green(0.49f, 0.86f, 0.62f),
		Dark(0.08f, 0.08f, 0.10f), Border(0.29f, 0.29f, 0.33f);

	auto Rect = [&](const FLinearColor& C, float X, float Y, float W, float H) { DrawRect(C, X * S, Y * S, W * S, H * S); };
	auto Text = [&](const FString& T, float X, float Y, const FLinearColor& C, float Scale) { DrawText(T, C, X * S, Y * S, Font, Scale * S); };

	float MX = 0.f, MY = 0.f;
	PC->GetMousePosition(MX, MY);
	const bool bClick = Eco->IsShopOpen() && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	auto Button = [&](float X, float Y, float W, float H, const FString& Label, bool bOn, const FLinearColor& Fill) -> bool
	{
		if (bOn) { Rect(Fill, X, Y, W, H); }
		else
		{
			Rect(Border, X, Y, W, 2); Rect(Border, X, Y + H - 2, W, 2); Rect(Border, X, Y, 2, H); Rect(Border, X + W - 2, Y, 2, H);
		}
		float TW = 0.f, TH = 0.f;
		GetTextSize(Label, TW, TH, Font, 0.7f * S);
		DrawText(Label, bOn ? Dark : Dim, X * S + (W * S - TW) * 0.5f, Y * S + (H * S - TH) * 0.5f, Font, 0.7f * S);
		return bOn && bClick && MX >= X * S && MX <= (X + W) * S && MY >= Y * S && MY <= (Y + H) * S;
	};

	// Credits and income (always visible)
	Rect(Panel, 32, 32, 260, 150);
	Rect(Orange, 32, 32, 6, 150);
	Text(TEXT("KREDITY"), 52, 42, Dim, 0.6f);
	Text(FString::Printf(TEXT("%.0f"), Eco->GetCredits()), 52, 62, Light, 1.6f);
	Text(FString::Printf(TEXT("+%.2f / s"), Eco->GetIncomePerSecond()), 52, 112, FLinearColor(0.95f, 0.72f, 0.29f), 0.7f);
	Text(FString::Printf(TEXT("limit %.0f / s"), Eco->GetZoneCapacity()), 160, 112, Dim, 0.7f);
	const double InvCap = Eco->GetInventoryCapacity();
	const float InvFill = InvCap > 0.0 ? FMath::Clamp(Eco->GetInventory() / InvCap, 0.0, 1.0) : 0.f;
	FText EventMsg;
	if (Eco->GetActiveMessage(EventMsg)) { Text(EventMsg.ToString(), 52, 190, Orange, 0.8f); }
	Text(FString::Printf(TEXT("PRACH %.0f / %.0f%s"), Eco->GetInventory(), InvCap, InvFill >= 1.f ? TEXT("  PL\u00c9 - prodej [F]") : TEXT("")), 52, 136, InvFill >= 1.f ? Orange : Dim, 0.6f);
	Rect(Border, 52, 158, 220, 8);
	Rect(FLinearColor(0.79f, 0.72f, 0.61f), 52, 158, 220 * InvFill, 8);

	// Zone labels in the world
	for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
	{
		const FVector P = Project(Z->GetActorLocation() + FVector(0, 0, 120));
		if (P.Z <= 0.f) { continue; }
		const FString Label = Z->bUnlocked ? FString::Printf(TEXT("%s - prach %.0f%%"), *Z->ZoneName, 100.0 * Z->Dust / Z->MaxDust())
			: FString::Printf(TEXT("%s - odemknout %.0f"), *Z->ZoneName, Z->UnlockCost);
		DrawText(Label, Z->bUnlocked ? Green : FLinearColor::Yellow, P.X, P.Y, Font, 0.7f * S);
	}

	for (ADustDepot* D : TActorRange<ADustDepot>(GetWorld()))
	{
		const FVector P = Project(D->GetActorLocation() + FVector(0, 0, 160));
		if (P.Z > 0.f) { DrawText(FString::Printf(TEXT("Dep\u00f3 [F] prodat prach - dod\u00e1no %d"), D->Delivered), Light, P.X, P.Y, Font, 0.7f * S); }
	}

	if (!Eco->IsShopOpen())
	{
		if (Eco->IsVacuuming() && !Eco->HasVacuumTarget()) { Text(TEXT("\u017d\u00e1dn\u00fd prach v dosahu - dojdi do zapra\u0161en\u00e9 z\u00f3ny"), 52, 160, Orange, 0.6f); }
	Text(TEXT("LMB vys\u00e1v\u00e1n\u00ed  |  F prodej v depu  |  E odemknout z\u00f3nu  |  1-6 n\u00e1kup  |  Tab obchod"), 32, 684, Light, 0.65f);
		return;
	}

	// Shop panel
	const float PX = 1280.f - 32.f - 408.f;
	Rect(Panel, PX, 32, 408, 656);
	Text(TEXT("OBCHOD"), PX + 24, 44, Light, 1.0f);
	Text(TEXT("Tab: zav\u0159\u00edt"), PX + 300, 52, Dim, 0.6f);

	const TArray<FLunarUpgradeDef>& Ups = GetDefault<ULunarEconomySettings>()->Upgrades;
	for (int32 i = 0; i < Ups.Num(); ++i)
	{
		const FLunarUpgradeDef& U = Ups[i];
		const float Y = 102.f + i * 58.f;
		const double Cost = Eco->GetNextCost(U.Id);
		const bool bAfford = Eco->GetCredits() >= Cost;
		Rect(Row, PX + 24, Y, 360, 52);
		Rect(Border, PX + 34, Y + 13, 26, 26);
		Text(FString::FromInt(i + 1), PX + 42, Y + 16, Light, 0.65f);
		Text(FString::Printf(TEXT("%s  \u00far. %d"), *U.DisplayName, Eco->GetLevel(U.Id)), PX + 72, Y + 6, bAfford ? Light : Dim, 0.7f);
		FString Effect;
		switch (U.Effect)
		{
		case ELunarUpgradeEffect::ManualPower: Effect = FString::Printf(TEXT("+%.1f prachu/s p\u0159i vys\u00e1v\u00e1n\u00ed"), U.EffectPerLevel); break;
		case ELunarUpgradeEffect::AutoIncome: Effect = FString::Printf(TEXT("+%.1f kredit\u016f/s automaticky"), U.EffectPerLevel); break;
		case ELunarUpgradeEffect::Multiplier: Effect = FString::Printf(TEXT("+%.0f%% ke ve\u0161ker\u00e9mu p\u0159\u00edjmu"), U.EffectPerLevel * 100.0); break;
		case ELunarUpgradeEffect::Capacity: Effect = FString::Printf(TEXT("+%.0f kapacita batohu"), U.EffectPerLevel); break;
		}
		Text(Effect, PX + 72, Y + 28, Dim, 0.55f);
		if (Button(PX + 292, Y + 4, 84, 44, FString::Printf(TEXT("%.0f"), Cost), bAfford, Orange))
		{
			Eco->BuyUpgrade(U.Id);
		}
	}

	Text(TEXT("Z\u00d3NY"), PX + 24, 458, Dim, 0.6f);
	float ZY = 478.f;
	for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
	{
		Rect(Row, PX + 24, ZY, 360, 54);
		Text(Z->ZoneName, PX + 36, ZY + 6, Light, 0.7f);
		if (Z->bUnlocked)
		{
			const float Fill = Z->MaxDust() > 0.0 ? FMath::Clamp(Z->Dust / Z->MaxDust(), 0.0, 1.0) : 0.f;
			Text(FString::Printf(TEXT("odem\u010deno - prach %.0f%%"), Fill * 100.f), PX + 36, ZY + 28, Green, 0.55f);
			Rect(Border, PX + 230, ZY + 22, 140, 8);
			Rect(FLinearColor(0.79f, 0.72f, 0.61f), PX + 230, ZY + 22, 140 * Fill, 8);
		}
		else
		{
			Text(FString::Printf(TEXT("+%.0f kredit\u016f/s kapacita"), Z->Capacity), PX + 36, ZY + 28, Dim, 0.55f);
			if (Button(PX + 262, ZY + 5, 112, 44, FString::Printf(TEXT("Odemknout %.0f"), Z->UnlockCost), Eco->GetCredits() >= Z->UnlockCost, Blue))
			{
				Z->TryUnlock();
			}
		}
		ZY += 60.f;
	}
}
