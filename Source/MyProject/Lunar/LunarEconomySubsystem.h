// Lunar Dust Co. - credits, upgrades and income. One instance per game world.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LunarEconomySubsystem.generated.h"

UCLASS()
class MYPROJECT_API ULunarEconomySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;

	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void SetVacuuming(bool bInVacuuming) { bVacuuming = bInVacuuming; }

	/** Shop panel state (UI only; lives here so the HUD and the character share it). */
	void SetShopOpen(bool bOpen) { bShopOpen = bOpen; }
	bool IsShopOpen() const { return bShopOpen; }

	/** Called by an unlocked ADustZone: raises how many credits/s the dust supply can support. */
	/** Called by ADustZone::TryUnlock. */
	void RegisterZone(class ADustZone* Zone) { Zones.Add(Zone); }

	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void AddZoneCapacity(double Amount) { ZoneCapacity += Amount; }

	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void AddCredits(double Amount) { Credits += Amount; }

	/** Buys one level of the upgrade. Returns false if unknown id or not enough credits. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	bool BuyUpgrade(FName Id);

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetZoneCapacity() const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetCredits() const { return Credits; }

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetIncomePerSecond() const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetNextCost(FName Id) const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	int32 GetLevel(FName Id) const { return Levels.FindRef(Id); }

	FString GetStatusText() const;

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual TStatId GetStatId() const override;
	/** Spawns three placeholder zones next to the player start if the level has none. */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	double Credits = 0.0;
	double ZoneCapacity = 0.0;
	bool bVacuuming = false;
	bool bShopOpen = false;
	TMap<FName, int32> Levels;
	TArray<TWeakObjectPtr<class ADustZone>> Zones;
	TArray<TWeakObjectPtr<class AAutomationUnit>> Units;

	/** One visible drone per owned level of any AutoIncome upgrade (max 12, ponytail: purely cosmetic). */
	void SyncUnits();
};
