// Lunar Dust Co. - credits, upgrades and income. One instance per game world.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/LunarTools.h"
#include "Lunar/DustZone.h" // TWeakObjectPtr<ADustZone> níže potřebuje úplný typ i při sestavení souboru mimo unity build
#include "Lunar/LunarSaveGame.h" // FLunarTowerSave (věže čekající na planetu)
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
	void SetVacFlow(double Flow) { VacFlow = Flow; }
	double GetVacFlow() const { return VacFlow; }

	/** The zone the player stands in (set by the character each frame); manual vacuuming only works with one. */
	void SetVacuumZone(class ADustZone* Zone) { VacuumZone = Zone; }
	bool IsVacuuming() const { return bVacuuming; }
	bool HasVacuumTarget() const;
	/** Dust per second the vacuum can take (base power + upgrades, with the multiplier). */
	double GetManualRate() const;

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

	/** Skill tree: the prerequisite node is owned (roots are always available). */
	UFUNCTION(BlueprintPure, Category = "Lunar")
	bool IsAvailable(FName Id) const;

	/** Skill tree: the node has reached its MaxLevel. */
	UFUNCTION(BlueprintPure, Category = "Lunar")
	bool IsMaxed(FName Id) const;

	/** Buys one level of the upgrade. Returns false if unknown id, locked, maxed or not enough credits. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	bool BuyUpgrade(FName Id);

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetZoneCapacity() const;

	/** Dust carried by the player. Vacuuming fills it, selling at the depot turns it into credits. */
	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetInventory() const { return Inventory; }

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetInventoryCapacity() const;

	/** Puts drilled dust into the backpack; returns what fitted. */
	double AddDust(double Amount) { const double Ok = FMath::Clamp(Amount, 0.0, GetInventoryCapacity() - Inventory); Inventory += Ok; return Ok; }

	/** Free-form counters and quest states (saved with the upgrade levels; e.g. q_net, stat_dug). */
	void SetLevel(FName Id, int32 Level) { Levels.FindOrAdd(Id) = Level; }

	// --- Nástroje a stanice na planetě ---
	bool bPlanetTools = false;                       // nástroje místo starého batohu (zapne se při startu na planetě)
	int32 ActiveTool = 0;                            // kontejner ve hře (Inventory) patří tomuto nástroji
	bool ToolOwned[LunarTools::Count] = { true, false, false, false, false, false, false };
	int32 ToolLevel[LunarTools::Count] = { 0, 0, 0, 0, 0, 0, 0 };
	double ToolKg[LunarTools::Count] = { 0, 0, 0, 0, 0, 0, 0 }; // prach v neaktivních nástrojích
	int32 StationMenu = 0;                           // 0 nic, 1 nákup, 2 vylepšení, 3 stavět (kreslí HUD)
	int32 BuildItem = 0;                             // 0 nestavím, 1 = pás v ruce (z menu Stavět)
	int32 BuildCount = 0; double BuildCost = 0.0; bool bBuildOk = true; FString BuildNote; // náhled stavění pro HUD
	TArray<FVector> PendBeltPos, PendBeltDir; TArray<int32> PendBeltCurve; // uložené pásy čekající na vytvoření světa
	double MachineKg = 0.0;                          // prach vysypaný do přijímače
	double IronKg = 0.0, GlowKg = 0.0;               // z toho u sebe: železný (magnet) a svítící prach (příplatek při vysypání)
	double MachineBonus = 0.0;                       // příplatek v přijímači (kr), vyplatí se s prodejem
	double PouredIronDay = 0.0;                      // železo vysypané dnes (denní zakázka)
	// ENERGETIKA (ALunarPower): elektřina v bateriích základny (kWh), zásoba kyslíku (kg), co čeká v rafinérii a v reaktoru
	double Energy = 15.0, BaseO2 = 6.0, RefineKg = 0.0, RefineIronKg = 0.0, ReactorKg = 0.0;
	bool bPowerOut = false;                          // baterie základny prázdné (nouzové napájení)
	int32 CapLevel = 0;                              // celkový upgrade kapacity (všechny nástroje)
	double CapMult() const { return FMath::Pow(1.25, CapLevel); }
	double ToolCapacity(int32 I) const { return LunarTools::Capacity(I, ToolLevel[I]) * CapMult(); }
	bool UpgradeCap();
	int32 FinaleStage = 0;                           // konec hry: 1 = BATSIGNAL stisknut, auto stojí v kráteru
	int32 RobotReachLevel = 0;                       // dosah robotů (spirála kolem kontejneru)
	int32 Chitin = 0;                                // chitin z pavouků: měna na vylepšení věží
	bool bQueenSlain = false;                        // pavoučí královna zabitá (už se neobjeví)
	TArray<FLunarNestSave> PendNests; bool bNestsPending = false, bNestsReady = false; // hnízda ze savu / nová hra
	int32 RobotStock = 0;                            // sebraní roboti v inventáři: další robot se položí zdarma
	bool UpgradeRobotReach();
	double TakeDust(double Amount) { const double Ok = FMath::Min(Amount, Inventory); Inventory -= Ok; return Ok; }
	/** U sebe jsou jen dva nástroje (slot 1 a 2); vyměnit je jde ve stanici NÁSTROJE. -1 = prázdný slot. */
	int32 Slots[2] = { 0, -1 };
	bool IsCarried(int32 Tool) const { return Tool >= 0 && (Slots[0] == Tool || Slots[1] == Tool); }
	void SelectSlot(int32 S) { if (S >= 0 && S < 2 && Slots[S] >= 0) { SelectTool(Slots[S]); } }
	void AssignSlot(int32 S, int32 Tool);
	/** Vysype prach z nástrojů u sebe (a z vozidla, když v něm sedíš) do kontejneru; vezme nejvýš Max kg. */
	double PourUpTo(double Max);
	// --- vozidlo z garáže (jedno; parkuje venku, když v něm nesedíš)
	bool bVehicleOwned = false;
	int32 VehLevel[LunarVehicles::Ups] = { 0, 0, 0 };
	double VehicleKg = 0.0;                          // prach v zásobníku zaparkovaného vozidla
	bool bDriving = false;                           // hráč sedí ve vozidle: Inventory = zásobník vozidla
	bool bVehPlaced = false; FVector VehPos = FVector::ZeroVector; FQuat VehRot = FQuat::Identity; // kde parkuje
	int32 VehType = 0;                               // které vozidlo je venku (0 zametač, 1 sběrač TS-9); druhé čeká v garáži
	bool bVeh2Owned = false;
	bool OwnsVehicle(int32 T) const { return T == 0 ? bVehicleOwned : bVeh2Owned; }
	const FLunarVehicleDef& VehDef() const { return LunarVehicles::Defs[FMath::Clamp(VehType, 0, LunarVehicles::Count - 1)]; }
	double VehicleCapacity() const { return LunarVehicles::Capacity(VehType, VehLevel[0]); }
	bool BuyVehicle(int32 T = 0);
	/** Garáž: vyjet s jiným vlastněným vozidlem (zaparkované zmizí v garáži, nové čeká před vraty). */
	bool SwitchVehicle(int32 T);
	bool UpgradeVehicle(int32 Up);
	void EnterVehicle() { if (bDriving) { return; } ToolKg[ActiveTool] = Inventory; Inventory = VehicleKg; bDriving = true; }
	void ExitVehicle() { if (!bDriving) { return; } VehicleKg = Inventory; Inventory = ToolKg[ActiveTool]; bDriving = false; }
	bool bShowEnd = false;                           // Měsíc je celý uklizený: HUD ukáže konec hry
	bool bEmergency = false;                         // nouzová páka v hale: pásy, lis a roboti stojí, světla základny rudá (neukládá se)
	TArray<FLunarTowerSave> PendTowers; bool bTowersPending = false; // věže ze savu, čekají na planetu
	TArray<uint8> PendDust; TArray<float> PendBeltStore; TArray<FVector> PendRobotHome; TArray<float> PendRobotTheta; // ze savu, čeká na planetu
	void SelectTool(int32 I);
	bool BuyTool(int32 I);
	bool UpgradeTool(int32 I);
	double Pour(double Share = -1.0);   // všechen prach z nástrojů do přijímače; Share = podíl do rafinérie (-1 = nastavení ENERGIE)
	double SellMachine(); // přijímač vysaje prach a připíše kredity

	/** Sells the whole inventory (1 dust = 1 credit). Returns the amount sold. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	double SellInventory();
	/** Dust sold straight away (drone terminals): 1 dust = 1 credit. */
	void SellDirect(double Dust) { Credits += Dust; DeliveredDust += Dust; RecordIncome(Dust); }
	/** Earned credits (deliveries and sales) go in a log; the HUD shows the average of the last minute instead of the momentary formula. */
	void RecordIncome(double Amount);
	double GetAverageIncome() const;
	TArray<TPair<double, float>> IncomeLog;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetCredits() const { return Credits; }
	/** Inventory of buildable items bought for a fixed price (index = EFab: 1 belt, 2 factory, 3 sell pad). */
	int32 GetStock(int32 Type) const { return Stock.IsValidIndex(Type) ? Stock[Type] : 0; }
	void AddStock(int32 Type, int32 N) { if (Stock.IsValidIndex(Type)) { Stock[Type] = FMath::Max(0, Stock[Type] + N); } }
	TArray<int32> Stock = { 0, 0, 0, 0 };
	/** A drone unloaded: pay its share of the automatic income earned since its last delivery. */
	void PayDrone(float Seconds)
	{
		const double Pay = AutoRate / FMath::Max(1, Units.Num()) * Seconds;
		Credits += Pay;
		RecordIncome(Pay);
		DeliveredDust += Pay; // ponytail: 1 credit of drone income counts as 1 delivered dust
	}

	/** Total of EffectPerLevel x owned level over all upgrades with this effect (turret count, turret damage, base integrity...). */
	double GetEffectSum(ELunarUpgradeEffect Effect) const;

	/** Current day (a night wave per day; saved). */
	UFUNCTION(BlueprintPure, Category = "Lunar")
	int32 GetDay() const { return Day; }

	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void SetDay(int32 NewDay) { Day = FMath::Max(1, NewDay); }

	/** Skill tree layers: 0 = only Layer I open. Higher layers are opened with UnlockNextTier (price = TierGates). */
	UFUNCTION(BlueprintPure, Category = "Lunar")
	int32 GetUnlockedTier() const { return UnlockedTier; }

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetDeliveredDust() const { return DeliveredDust; }

	/** Price of the next layer, or null when all layers are open. */
	const struct FLunarTierGate* GetNextGate() const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	bool CanUnlockNextTier() const;

	UFUNCTION(BlueprintCallable, Category = "Lunar")
	bool UnlockNextTier();

	/** Multiplier on drone income (1 = normal). Events like the solar storm lower it for a while. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void SetAutoScale(double Scale) { AutoScale = Scale; }

	/** One-line message for the player (event announcements). Shown by the HUD until Seconds pass. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void ShowMessage(const FText& Text, float Seconds, FName Voice = TEXT("blip_base"));

	/** How many characters of the active message are typed out so far (Animal-Crossing style, 35 chars/s). */
	int32 GetShownChars() const;

	bool GetActiveMessage(FText& OutText) const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetIncomePerSecond() const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	double GetNextCost(FName Id) const;

	UFUNCTION(BlueprintPure, Category = "Lunar")
	int32 GetLevel(FName Id) const { return Levels.FindRef(Id); }

	FString GetStatusText() const;

	/** True while a save is being applied (zones unlock silently then). */
	bool IsLoading() const { return bLoading; }

	/** Writes credits, upgrade levels and unlocked zones to the save slot (also runs every 30 s and when the world ends). */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	void SaveToSlot();

	/** Deletes the save; nothing is saved again until the next game start. */
	void ResetSave();

	/** Main menu with 3 save slots, shown at the start of a rendered game (skip with -nomenu). */
	bool IsMenuOpen() const { return bMenu; }
	/** Načíst hru z pauzovacího menu: pozice, kterou má příští načtení levelu rovnou spustit (bez hlavního menu). */
	static int32& PendingSlot() { static int32 P = 0; return P; }
	int32 GetSlot() const { return Slot; }
	/** Plays slot 1..3 (a new game if it is empty). */
	void PlaySlot(int32 InSlot);
	void DeleteSlot(int32 InSlot);
	void RefreshSlots();
	/** "Den 5, 22281 kreditu" or empty for an empty slot. */
	FString GetSlotInfo(int32 InSlot) const { return SlotInfo.IsValidIndex(InSlot - 1) ? SlotInfo[InSlot - 1] : FString(); }
	static FString SlotName(int32 InSlot) { return InSlot <= 1 ? FString(TEXT("Lunar")) : FString::Printf(TEXT("Lunar%d"), InSlot); } // slot 1 keeps the old save

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual TStatId GetStatId() const override;
	/** Spawns three placeholder zones next to the player start if the level has none. */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	double Credits = 0.0;
	double DeliveredDust = 0.0;
	int32 UnlockedTier = 0;
	int32 Day = 1;
	bool bLoaded = false;
	bool bLoading = false;
	bool bWon = false;
	bool bSkipSave = false;
	bool bMenu = false;
	int32 Slot = 1;
	TArray<FString> SlotInfo;
	float SaveTimer = 0.f;
	void LoadFromSlot();
	double Inventory = 0.0;

	/** Gross dust/s from manual vacuuming (0 when idle or backpack full) and from automation, both with multiplier, before the zone cap. */
	void GetGross(double& Manual, double& Auto) const;
	double ZoneCapacity = 0.0;
	bool bVacuuming = false;
	double VacFlow = 0.0; // dust per second sucked by hand right now (display)
	bool bShopOpen = false;
	TMap<FName, int32> Levels;
	TArray<TWeakObjectPtr<class ADustZone>> Zones;
	TWeakObjectPtr<class ADustZone> VacuumZone;
	bool bTeleported = false;
	double AutoScale = 1.0;
	FText EventMessage;
	double MessageUntil = 0.0;
	double MessageStart = 0.0;
	FName MessageVoice;
	int32 BlipChar = 0; // next character index that may blip
	double AutoRate = 0.0; // credits/s earned by drones, paid out in lumps when they unload
	TArray<TWeakObjectPtr<class AAutomationUnit>> Units;

	/** One visible drone per owned level of any AutoIncome upgrade (max 12, ponytail: purely cosmetic). */
	void SyncUnits();
};
