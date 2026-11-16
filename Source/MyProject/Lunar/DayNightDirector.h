// THE LAST SWEEP - den a noc. Den 150 s: vysávání a stavění. Soumrak 15 s: siréna, na kompasu a na obzoru se ukážou doupata,
// ze kterých pavouci vylezou. Noc 75 s: pavouci jdou po prachu (kontejnery, sklad, roboti, základna), věže a hráč je střílí.
// Úsvit: ranní hlášení (zabití, chitin, snědený prach, omráčení roboti), opravy věží a základny stojí kredity.
// C++ dělá práci; Blueprint potomek BP_DayNight reaguje na události (OnTwilight, OnDawnReport) a rozhoduje o siréně a majácích.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayNightDirector.generated.h"

class ATurret;
class ULunarEconomySubsystem;

UENUM(BlueprintType)
enum class ENightPhase : uint8 { Day, Twilight, Night };

/** Ranní hlášení za poslední noc. */
struct FNightReport
{
	int32 Day = 0, Kills = 0, Chitin = 0, Stunned = 0, TowersLost = 0;
	double Eaten = 0.0, Repair = 0.0, Bonus = 0.0;
	bool bHeld = true;
};

UCLASS(Blueprintable)
class MYPROJECT_API ADayNightDirector : public AActor
{
	GENERATED_BODY()

public:
	ADayNightDirector();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float DayLength = 360.f;   // 6 min (hráči 2,5 min nestačily)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float NightLength = 150.f;  // 2,5 min

	/** Soumrak před nocí: siréna a ukazatele doupat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float TwilightLength = 15.f;

	/** Oprava základny: kreditů za bod integrity (krát den). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	double RepairPerHP = 3.0;

	/** Directional light intensity at night, as a share of the day value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float NightLightScale = 0.08f;

	/** Base integrity without upgrades. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float BaseMaxHealth = 100.f;

	/** Credits paid at dawn for each day survived (times the day number). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	double DawnBonusPerDay = 40.0;

	UFUNCTION(BlueprintPure, Category = "DayNight")
	bool IsNight() const { return bNight; }
	/** Souboj s královnou: denní/noční hudba ztichne (hraje hudba souboje). */
	void DuckMusic(bool bDuck);

	UFUNCTION(BlueprintPure, Category = "DayNight")
	ENightPhase GetPhase() const { return bNight ? ENightPhase::Night : bTwilight ? ENightPhase::Twilight : ENightPhase::Day; }

	/** Tma: soumrak nebo noc (reflektory svítí). */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	bool IsDark() const { return bNight || bTwilight || bEclipse; }
	/** Zatmění Slunce (ALunarAmbience): ve dne se chová jako noc. */
	static bool bEclipse;

	/** Soumrak začal: Lairs = počet doupat. C++ výchozí: siréna + majáky (BP_DayNight to dělá ve svém grafu). */
	UFUNCTION(BlueprintNativeEvent, Category = "DayNight")
	void OnTwilight(int32 Day, int32 NumLairs);

	/** Ranní hlášení. C++ výchozí: zhasne majáky. */
	UFUNCTION(BlueprintNativeEvent, Category = "DayNight")
	void OnDawnReport(int32 Day, int32 Kills, int32 Chitin, float DustEaten, int32 RobotsStunned, float RepairCost, bool bBaseHeld);

	/** Siréna (2D) a hláška o soumraku. */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void SoundSiren();

	/** Zvuk z /Game/Audio bez prostoru (např. SFX_ZoneDone). */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void PlaySfx(FName Sound, float Volume = 1.f);

	/** Červené majáky nad doupaty (vidět z dálky). */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void ShowLairBeacons(bool bOn);

	/** Doupata dnešní noci (body na povrchu) pro kompas v HUD. */
	const TArray<FVector>& GetLairs() const { return Lairs; }
	const FNightReport& GetReport() const { return Report; }
	float ReportLeft = 0.f;   // HUD ukazuje hlášení, dokud > 0
	FNightReport Night;       // počítadla probíhající noci
	void NoteKill() { ++Night.Kills; }
	void NoteChitin() { ++Night.Chitin; }
	void NoteEaten(double Kg) { Night.Eaten += Kg; }
	void NoteStun() { ++Night.Stunned; }
	void NoteTowerLost() { ++Night.TowersLost; }

	UFUNCTION(BlueprintPure, Category = "DayNight")
	int32 GetDay() const;

	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetTimeLeft() const { return FMath::Max(0.f, TimeLeft); }

	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetBaseHealth() const { return BaseHealth; }

	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetMaxBaseHealth() const;

	UFUNCTION(BlueprintPure, Category = "DayNight")
	int32 GetEnemiesAlive() const;

	/** An enemy reached the base. */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void DamageBase(float Amount);

	/** Starts the night / the next day right now (console lunar.night, lunar.day). */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void StartNight();

	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void StartDay();

	/** Soumrak hned teď (konzole lunar.twilight). */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void StartTwilight();

	/** Implement in Blueprint: sound, sky, UMG banner. Message is already in Czech. */
	UFUNCTION(BlueprintImplementableEvent, Category = "DayNight")
	void OnNightStarted(int32 Day, const FText& Message);

	UFUNCTION(BlueprintImplementableEvent, Category = "DayNight")
	void OnDawn(int32 Day, bool bBaseHeld);

	UFUNCTION(BlueprintImplementableEvent, Category = "DayNight")
	void OnBaseHit(float Health);

private:
	/** Looping background music, one calm track for the day and one tense for the night; cross-faded. */
	UPROPERTY()
	class UAudioComponent* MusicDay;
	UPROPERTY()
	class UAudioComponent* MusicNight;
	void SetMusic(bool bNightTrack);
	bool bNight = false, bTwilight = false;
	float TimeLeft = 0.f;
	TArray<FVector> Lairs;
	int32 LairBonus = 0;
	UPROPERTY() TArray<class UStaticMeshComponent*> Beacons;
	FNightReport Report;
	void PickLairs();
	float BaseHealth = -1.f; // set on the first tick
	int32 SpawnLeft = 0;
	float SpawnTimer = 0.f;
	float SpawnInterval = 1.f;

	TArray<TWeakObjectPtr<ATurret>> Turrets;
	TWeakObjectPtr<class ADirectionalLight> Sun;
	float SunIntensity = 0.f;
	float SunScale = 1.f, NightGlow = 0.f;
	float SunSearch = 0.f;

	void SpawnEnemy();
	void SyncTurrets(ULunarEconomySubsystem& Eco);
	void UpdateSun(float DeltaSeconds);
	void Dawn(bool bHeld);
};