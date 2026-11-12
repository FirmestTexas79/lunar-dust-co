// Lunar Dust Co. - shared economy types.
#pragma once

#include "CoreMinimal.h"
#include "Lunar/LunarBalance.h"
#include "LunarTypes.generated.h"

/** What an upgrade level changes. */
UENUM(BlueprintType)
enum class ELunarUpgradeEffect : uint8
{
	ManualPower UMETA(DisplayName = "Manual power (credits/s while vacuuming)"),
	AutoIncome UMETA(DisplayName = "Automatic income (credits/s)"),
	Multiplier UMETA(DisplayName = "Income multiplier (added to 1.0)"),
	Capacity UMETA(DisplayName = "Backpack capacity (dust units)"),
	TurretCount UMETA(DisplayName = "Defense turrets built (max 4)"),
	TurretDamage UMETA(DisplayName = "Turret damage per shot (added)"),
	BaseHealth UMETA(DisplayName = "Base integrity (added)"),
	DrillSize UMETA(DisplayName = "Hand drill width in 2.5 cm voxels (added to 2)"),
	Gear UMETA(DisplayName = "Personal gear (read by the character: oxygen tank, flashlight)")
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

	/** Skill tree: how many levels can be bought. 0 = unlimited, 1 = one-time unlock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxLevel = 0;

	/** Skill tree: id of the node that must be owned (level >= 1) before this one can be bought. None = root. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Requires;

	/** Skill tree layout: Branch is the shop tab, Column the chain inside it, Tier the layer (row, 0 = Layer I). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Branch = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Column = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Tier = 0;
};

/** Price of opening the next skill tree layer. Credits are spent; delivered dust is a threshold (not spent). New currencies get a field here. */
USTRUCT(BlueprintType)
struct FLunarTierGate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double Credits = 0.0;

	/** Total dust delivered to the company so far (selling + drones). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double DeliveredDust = 0.0;
};

namespace LunarEconomy
{
	/** Cost of the next level when `Level` levels are already owned. */
	inline double CostOfNextLevel(double BaseCost, double CostGrowth, int32 Level)
	{
		return BaseCost * FMath::Pow(CostGrowth, static_cast<double>(Level));
	}

	/** True when no more levels can be bought (MaxLevel 0 = unlimited). */
	inline bool IsMaxed(int32 MaxLevel, int32 Level)
	{
		return MaxLevel > 0 && Level >= MaxLevel;
	}

	/** One tick of a zone's dust stock: dust is consumed by income and re-settles at Capacity*SettleFraction per second. */
	inline double StepDust(double Dust, double Max, double Capacity, double SettleFraction, double Consumed, double Dt)
	{
		return FMath::Clamp(Dust - Consumed + Capacity * SettleFraction * Dt, 0.0, Max);
	}

	/** Income is limited by how much dust the unlocked zones can supply per second. */
	inline double CapIncome(double GrossIncome, double ZoneCapacity)
	{
		return FMath::Min(GrossIncome, ZoneCapacity);
	}
}

namespace LunarWaves
{
	/** Night wave for day `Day` (1-based): count, enemy health and speed grow with the day. */
	inline int32 WaveCount(int32 Day) { return FMath::Min(4 + 2 * (Day - 1), 40); }
	inline float EnemyHealth(int32 Day) { return LunarBalance::Spider(Day); }
	inline float EnemySpeed(int32 Day) { return FMath::Min(170.f + 6.f * (Day - 1), 300.f); }
}

namespace LunarArena
{
	// One big world built in code (ULunarEconomySubsystem::OnWorldBeginPlay): 300 m (X) x 200 m (Y), 50 m of diggable ground under the floor.
	// Three locations like the sketch: 1 base (north-west), 2 surroundings (north-east), 3 crater (south). Each has a 5 x 5 m dig zone.
	inline const FVector Floor(0.0, 0.0, 50000.0);
	inline const FVector Base(50.0, -6100.0, 50000.0);
	inline constexpr double WorldMinX = -7000.0, WorldMaxX = 23000.0, WorldMinY = -10000.0, WorldMaxY = 10000.0;
	inline const FVector2D ZoneCenter[3] = { FVector2D(900.0, -7600.0), FVector2D(545.0, 4900.0), FVector2D(15000.0, -270.0) }; // the crater dig spot is in the middle of its flat floor
	// Where the content of the old line-shaped arena (base / sectors A, B / crater) was moved to, per location.
	inline const FVector S1(1250.0, -6100.0, 0.0), S2(-2555.0, 3530.0, 0.0), S3(9100.0, -270.0, 0.0);
}