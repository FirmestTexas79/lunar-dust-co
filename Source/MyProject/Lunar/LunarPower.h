// THE LAST SWEEP - ENERGETIKA základny (místnost ENERGIE v levém šestiúhelníku, menu stanice 7, Tools/make_power_suit_blender.py).
//   Dvě zásoby: ELEKTŘINA v bateriích (kWh) a KYSLÍK v nádržích (kg). 1 minuta hry = 1 hodina (výkon v kW, energie v kWh).
//   ZDROJE:  RTG 1,2 kW stále | SOLÁRNÍ PANELY 0,5 kW každý jen ve dne (od 4. dne, nejvýš 6) | REAKTOR spaluje svítící prach
//            (1 kg = 4 kWh, 12 kW, palivo v reaktoru nevyhasíná - kdo ho donese před úsvitem, má zásobu).
//   SPOTŘEBA: základna 0,5 kW (v noci 0,9 kW), roboti 0,15 kW každý (víc robotů v noci vybije baterie), rafinérie 2 kW
//     (jen nad rezervou 2 kWh), nabíjení svítilny. Výpadek končí, až se baterie nabijí na 3 kWh.
//   KYSLÍK: RAFINÉRIE taví prach a elektrolýzou z něj dělá kyslík (regolit 40 %, železný prach 60 % hmotnosti; playtest: 10 % bylo skoro nic), 0,1-0,35 kg/s.
//     Láhev skafandru se v základně plní ze zásob (1 kg na plnou láhev, větší láhev víc). Otevřený vchod = únik 0,04 kg/s.
//   PRACH: přijímač posílá nastavený podíl (0-100 %) vysypaného prachu do rafinérie místo prodeje; svítící prach jde do reaktoru.
//   BEZ PROUDU: baterie na nule = nouzové napájení (rudá světla, stroje stojí, rafinérie nejede, svítilna se nenabíjí).
//   Stav se ukládá do úrovní (pw_*). Konzole: lunar.power [fill|empty|info], test lunar.powertest.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarPower.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class ALunarHUD;
class ULunarEconomySubsystem;

namespace LunarPower
{
	constexpr double RTG = 1.2, BaseLoad = 0.5, EmergencyLoad = 0.15, RobotLoad = 0.15, SolarKW = 0.5, RefKWhPerKg = 0.33, ReactorKWhPerKg = 4.0, ReactorBurn = 0.05;
	constexpr double YieldRegolith = 0.40, YieldIron = 0.60, LeakKgS = 0.04, KgPerBottle = 1.0, KWhPerBatteryPct = 0.004;
	inline const double BatCap[4] = { 20.0, 40.0, 80.0, 160.0 };
	inline const int32 BatCost[3] = { 800, 2000, 5000 };
	inline const double TankCap[3] = { 8.0, 16.0, 32.0 };
	inline const int32 TankCost[2] = { 700, 2200 };
	inline const double RefRate[3] = { 0.10, 0.20, 0.35 };
	inline const int32 RefCost[2] = { 900, 2400 };
	constexpr int32 ReactorCost = 2500, SolarCost = 1500, SolarMax = 6, SolarDay = 4;
	inline const int32 SplitPct[5] = { 0, 25, 50, 75, 100 };
	double EnergyCap(const ULunarEconomySubsystem* Eco);
	double O2Cap(const ULunarEconomySubsystem* Eco);
}

UCLASS()
class MYPROJECT_API ALunarPower : public AActor
{
	GENERATED_BODY()
public:
	ALunarPower();
	virtual void Tick(float Dt) override;
	static ALunarPower* Get(const UWorld* W);
	void Draw(ALunarHUD* H);
	/** Okamžitý výkon (kW): výroba a spotřeba, pro HUD a menu. */
	double Gen = 0.0, Load = 0.0, GenRTG = 0.0, GenSolar = 0.0, GenReactor = 0.0, LoadBase = 0.0, LoadRobots = 0.0, LoadRefinery = 0.0;
	bool bRefining = false, bBurning = false;
	/** Menu ENERGIE: koupě/vylepšení (0 baterie, 1 nádrže, 2 rafinérie, 3 reaktor, 4 solární panel); true = povedlo se. */
	bool Buy(int32 What);
	/** Vysype nádrž nástroje rovnou do rafinérie (svítící prach do reaktoru). */
	double PourHere();
	void TestLayout();
	FVector ConsoleAt() const { return ConsolePos; }
private:
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	UPROPERTY() TArray<UStaticMeshComponent*> BatLeds;
	UPROPERTY() TArray<UStaticMeshComponent*> TankRacks;
	UPROPERTY() TArray<UStaticMeshComponent*> BatRacks;
	UPROPERTY() TArray<UStaticMeshComponent*> Solars;
	UPROPERTY() UStaticMeshComponent* Melt = nullptr;
	UPROPERTY() UStaticMeshComponent* Core = nullptr;
	UPROPERTY() UStaticMeshComponent* ReactorMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* Screen = nullptr;
	UPROPERTY() UStaticMeshComponent* O2Gauge = nullptr;
	UPROPERTY() UPointLightComponent* MeltLight = nullptr;
	UPROPERTY() UPointLightComponent* CoreLight = nullptr;
	UPROPERTY() UAudioComponent* Hum = nullptr;
	UPROPERTY() class UMaterialInstanceDynamic* MMelt = nullptr;
	UPROPERTY() class UMaterialInstanceDynamic* MCore = nullptr;
	UPROPERTY() class UMaterialInstanceDynamic* MScreen = nullptr;
	FTransform RoomTf;
	FVector ConsolePos = FVector::ZeroVector;
	bool bBuilt = false, bLoaded = false, bNear = false;
	float SaveT = 0.f, T = 0.f, LeakMsgT = 0.f;
	int32 BuiltBat = -1, BuiltTank = -1, BuiltSolar = -1, BuiltReactor = -1;
	void Build();
	void Refresh(ULunarEconomySubsystem* Eco);
	UStaticMeshComponent* Part(const TCHAR* Mesh, const FVector& Loc, float Yaw, const FVector& Scale = FVector(1.f), bool bCollide = true);
	void Persist(ULunarEconomySubsystem* Eco);
};
