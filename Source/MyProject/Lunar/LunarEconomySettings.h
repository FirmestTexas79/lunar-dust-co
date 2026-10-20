// Lunar Dust Co. - balance table, editable in Project Settings and stored as text in Config/DefaultGame.ini.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/EventDirector.h"
#include "Lunar/DayNightDirector.h"
#include "LunarEconomySettings.generated.h"

class UNiagaraSystem;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Lunar Dust Co"))
class MYPROJECT_API ULunarEconomySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	ULunarEconomySettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Credits per second while vacuuming, before any upgrade. */
	UPROPERTY(Config, EditAnywhere, Category = "Economy")
	double BaseManualPower = 1.0;

	/** Backpack size (dust units) before any upgrade. Vacuuming stops when it is full; sell at the depot. */
	UPROPERTY(Config, EditAnywhere, Category = "Economy")
	double BackpackCapacity = 100.0;

	/** Dust capacity (credits/s) of the starting area. Unlocked ADustZone actors add their own. */
	UPROPERTY(Config, EditAnywhere, Category = "Economy")
	double StartCapacity = 20.0;

	UPROPERTY(Config, EditAnywhere, Category = "Economy")
	TArray<FLunarUpgradeDef> Upgrades;

	/** Gate i opens skill tree Layer i+2 (element 0 = Layer II, element 1 = Layer III). */
	UPROPERTY(Config, EditAnywhere, Category = "Economy")
	TArray<FLunarTierGate> TierGates;

	/** Blueprint child of AEventDirector to spawn (e.g. BP_EventDirector). Empty = the plain C++ class. */
	UPROPERTY(Config, EditAnywhere, Category = "Events")
	TSoftClassPtr<AEventDirector> EventDirectorClass;

	/** Blueprint child of ADayNightDirector to spawn (BP_DayNight). Empty or missing asset = the plain C++ class. */
	UPROPERTY(Config, EditAnywhere, Category = "Events")
	TSoftClassPtr<ADayNightDirector> DayNightDirectorClass;

	/** Niagara system for the dust flying into the vacuum (user params: Source, Target as positions). Empty = simple built-in motes. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects")
	TSoftObjectPtr<UNiagaraSystem> VacuumEffect;
};
