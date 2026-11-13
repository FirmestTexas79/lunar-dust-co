// THE LAST SWEEP - noční obrana. Věže se staví v menu Stavět (Tab) kamkoli na Měsíc:
//  Prachomet (rychlá, střílí dávky prachu), Těžká věž (pomalý minomet na cihly z lisu, plošný zásah), Reflektor (oslní a zpomalí
//  pavouky, odpuzuje je, nestřílí) a Sklad munice (prach + cihly; věže do 15 m si z něj samy dobíjejí zásobník).
// Munici dodá hráč (E vysype prach do skladu nebo Prachometu) nebo pás (tankery a cihly, které na konci pásu dojedou ke skladu/věži).
// Pavouci věže koušou; zničená věž nestřílí do úsvitu, ráno se opraví za kredity. Chitin z pavouků = vylepšení věží (klávesa U).
// C++ dělá výpočty, Blueprint potomek BP_Tower rozhoduje o efektech výstřelu (OnFired) a reaguje na nový cíl a zničení.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarTower.generated.h"

class UStaticMeshComponent;
class USpotLightComponent;
class ALunarPlanet;
class AEnemyUnit;
class ULunarEconomySubsystem;
class APlayerController;

UENUM(BlueprintType)
enum class ETowerKind : uint8
{
	Agile UMETA(DisplayName = "Prachomet"),
	Heavy UMETA(DisplayName = "Tezka vez"),
	Light UMETA(DisplayName = "Reflektor"),
	Depot UMETA(DisplayName = "Sklad munice"),
};

namespace LunarTowers
{
	constexpr int32 Kinds = 4;
	inline const double Price[Kinds] = { 1200.0, 2600.0, 900.0, 1000.0 };
	inline const float Range[Kinds] = { 1800.f, 2800.f, 2300.f, 1500.f };   // dostřel; u skladu dosah zásobování
	inline const float MaxHP[Kinds] = { 120.f, 280.f, 90.f, 220.f };
	inline const float Footprint[Kinds] = { 90.f, 110.f, 95.f, 135.f };     // poloměr stavby (cm)
	inline const TCHAR* Name[Kinds] = { TEXT("PRACHOMET"), TEXT("TĚŽKÁ VĚŽ"), TEXT("REFLEKTOR"), TEXT("SKLAD MUNICE") };
	constexpr double AgileShotKg = 0.15, AgileMag = 8.0;     // prach na výstřel, zásobník Prachometu
	constexpr double HeavyMag = 6.0;                          // cihel v zásobníku Těžké věže
	constexpr double DepotDust = 300.0, DepotBricks = 60.0;   // kapacita skladu (úroveň +50 %)
	constexpr int32 MaxLevel = 3;
	inline int32 UpgradeCost(int32 Level) { return Level == 0 ? 3 : Level == 1 ? 6 : 10; } // chitinu
}

UCLASS(Blueprintable)
class MYPROJECT_API ALunarTower : public AActor
{
	GENERATED_BODY()

public:
	ALunarTower();
	virtual void Tick(float Dt) override;

	/** Postaví věž (Blueprint BP_Tower, když existuje) na povrch planety; Yaw = natočení kolem svislice. */
	static ALunarTower* Spawn(UWorld* W, ETowerKind Kind, ALunarPlanet* Planet, const FVector& At, float Yaw);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower") ETowerKind Kind = ETowerKind::Agile;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower") int32 Level = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower") float Health = 100.f;
	/** Násobek kadence (Blueprint ji může měnit v Class Defaults). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tower") float FireRateScale = 1.f;

	/** Zásobník: kg prachu (Prachomet, sklad), cihly (Těžká věž; sklad v Bricks). */
	double Ammo = 0.0, Bricks = 0.0;
	float Yaw = 0.f;

	UFUNCTION(BlueprintPure, Category = "Tower") bool IsDisabled() const { return Health <= 0.f; }
	UFUNCTION(BlueprintPure, Category = "Tower") float GetMaxHealth() const;
	UFUNCTION(BlueprintPure, Category = "Tower") float GetRange() const;
	UFUNCTION(BlueprintPure, Category = "Tower") float GetAmmoFraction() const;

	/** Výstřel: C++ už spočítal zásah, tady se přehrají efekty. Blueprint ho může přepsat (BP_Tower: Switch podle Kind). */
	UFUNCTION(BlueprintNativeEvent, Category = "Tower") void OnFired(ETowerKind InKind, FVector At);
	UFUNCTION(BlueprintImplementableEvent, Category = "Tower") void OnTargetAcquired(AActor* NewTarget);
	UFUNCTION(BlueprintImplementableEvent, Category = "Tower") void OnTowerDisabled();
	UFUNCTION(BlueprintImplementableEvent, Category = "Tower") void OnUpgraded(int32 NewLevel);

	/** Záblesk a kouř u ústí hlavně (velikost 1 = Prachomet). */
	UFUNCTION(BlueprintCallable, Category = "Tower") void MuzzleFx(float Scale = 1.f);
	/** Zvuk věže v prostoru (název z /Game/Audio, např. SFX_TowerAgile). */
	UFUNCTION(BlueprintCallable, Category = "Tower") void PlayTowerSound(FName Sound, float Volume = 1.f);
	UFUNCTION(BlueprintCallable, Category = "Tower") FVector MuzzleLocation() const;

	/** Pavouk kouše (hp). */
	void Bite(float Dmg);
	/** Pavouk žere prach ze skladu/Prachometu; vrátí snědené kg. */
	double EatDust(double Kg);
	/** Prach, který tu pavouky láká (sklad, zásobník). */
	double DustValue() const { return Kind == ETowerKind::Heavy ? Bricks * 0.5 : Ammo; }
	/** Hráč vysype prach (E). Vrátí, kolik se vešlo. */
	double AcceptDust(double Kg);
	/** Kolik prachu se ještě vejde (Prachomet, sklad). */
	double DustRoom() const;
	/** Konec pásu: tanker (prach) nebo cihla. */
	bool AcceptItem(double Kg, bool bBrick);
	/** Úsvit: oprava, vrátí cenu v kreditech. */
	double RepairCost() const;
	void Repair() { Health = GetMaxHealth(); SetDisabledLook(false); }
	bool Upgrade();
	FString Label() const;

	// stavění (menu Stavět: BuildItem 5-8) a ovládání u věže
	static void BuildTick(APlayerController* PC, APawn* Me, ULunarEconomySubsystem* Eco, ALunarPlanet* Pl, ETowerKind Kind, bool bClick, bool bRemove, bool bRotate);
	static void HideGhost();
	/** Pás končí u věže/skladu, který bere tento druh zboží. */
	static ALunarTower* SinkAt(UWorld* W, const FVector& P, bool bBrick);
	/** Nejbližší věž do MaxDist (pro E a U). */
	static ALunarTower* Near(UWorld* W, const FVector& P, float MaxDist);

	USceneComponent* GetHead() const;
	bool IsGhost() const { return bGhost; }
	/** Stopa výstřelu Prachometu: prachová čára k cíli a obláček na zásahu. */
	UFUNCTION(BlueprintCallable, Category = "Tower") void ShotFx(FVector At);

private:
	UPROPERTY() UStaticMeshComponent* BaseMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* Head = nullptr;
	UPROPERTY() UStaticMeshComponent* Beam = nullptr;
	UPROPERTY() UStaticMeshComponent* Lens = nullptr;
	UPROPERTY() USpotLightComponent* Spot = nullptr;
	UPROPERTY() UStaticMeshComponent* Feed = nullptr;   // svítící kabel ke skladu při dobíjení
	bool bGhost = false;
	int32 LitState = -1;
	float ShadowT = 0.f;
	float Cool = 0.f, Refill = 0.f, Sweep = 0.f, FeedT = 0.f, SmokeT = 0.f, HeadYaw = 0.f, HeadPitch = 0.f;
	TWeakObjectPtr<AEnemyUnit> Target;
	TWeakObjectPtr<class ALunarNest> TNest;   // cíl bez pavouků: stavba hnízda
	int32 TPart = -1;
	float NestScan = 0.f;
	TWeakObjectPtr<ALunarPlanet> Planet;

	struct FShell { FVector From, To; float T = 0.f, Fall = 0.9f; UStaticMeshComponent* M = nullptr; };
	TArray<FShell> Shells;

	void Setup(ETowerKind InKind, ALunarPlanet* Pl);
	void PickTarget();
	void Aim(float Dt, const FVector& At, float TurnSpeed);
	void FireAgile();
	void FireHeavy();
	void TickShells(float Dt);
	void TickLight(float Dt);
	void PullAmmo(float Dt);
	void SetDisabledLook(bool bOff);
	void SetGhostLook(bool bOk);
	float HeadZ() const;
	FVector Up() const;
};

/** Úlomek chitinu (nebo pytel prachu, který pavouk snědl): leží na zemi, vysavač ho přitáhne. */
UCLASS()
class MYPROJECT_API ALunarPickup : public AActor
{
	GENERATED_BODY()
public:
	ALunarPickup();
	virtual void Tick(float Dt) override;
	/** Kg > 0 = pytel prachu, jinak chitin. */
	static ALunarPickup* Drop(UWorld* W, ALunarPlanet* Pl, const FVector& At, double Kg);
	/** Jádro hnízda: N chitinu najednou (větší, svítí). */
	static ALunarPickup* DropChitin(UWorld* W, ALunarPlanet* Pl, const FVector& At, int32 N);
	double Kg = 0.0;
	int32 ChitinN = 1;
private:
	UPROPERTY() UStaticMeshComponent* Mesh = nullptr;
	TWeakObjectPtr<ALunarPlanet> Planet;
	FVector Vel = FVector::ZeroVector;
	float Age = 0.f;
	bool bLanded = false;
};
