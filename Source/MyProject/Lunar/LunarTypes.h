// Lunar Dust Co. - shared economy types.
#pragma once

#include "CoreMinimal.h"
#include "LunarTypes.generated.h"

/** What an upgrade level changes. */
UENUM(BlueprintType)
enum class ELunarUpgradeEffect : uint8
{
	ManualPower UMETA(DisplayName = "Manual power (credits/s while vacuuming)"),
	AutoIncome UMETA(DisplayName = "Automatic income (credits/s)"),
	Multiplier UMETA(DisplayName = "Income multiplier (added to 1.0)")
};

/** One upgrade row of the balance table. Edited in Project Settings > Game > Lunar Dust Co. */
USTRUCT(BlueprintType)
struct FLunarUpgradeDef
{
	GENERATED_BODY()

	/** Short unique id used in console commands, e.g. "vac". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString DisplayName;

	/** Price of the first level (credits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double BaseCost = 10.0;

	/** Price grows by this factor per owned level: cost = BaseCost * CostGrowth^level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double CostGrowth = 1.15;

	/** Effect added per owned level (unit depends on Effect). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double EffectPerLevel = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ELunarUpgradeEffect Effect = ELunarUpgradeEffect::ManualPower;
};

namespace LunarEconomy
{
	/** Cost of the next level when `Level` levels are already owned. */
	inline double CostOfNextLevel(double BaseCost, double CostGrowth, int32 Level)
	{
		return BaseCost * FMath::Pow(CostGrowth, static_cast<double>(Level));
	}

	/** Income is limited by how much dust the unlocked zones can supply per second. */
	inline double CapIncome(double GrossIncome, double ZoneCapacity)
	{
		return FMath::Min(GrossIncome, ZoneCapacity);
	}
}
