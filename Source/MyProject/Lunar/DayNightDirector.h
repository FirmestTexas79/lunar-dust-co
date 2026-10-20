// Lunar Dust Co. - day and night. Day: vacuum and sell. Night: a wave of enemies walks to the base; the player shoots (right mouse button)
// and defense turrets (skill tree tab OBRANA) help. C++ does the work; the Blueprint child BP_DayNight reacts to the events below.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayNightDirector.generated.h"

class ATurret;
class ULunarEconomySubsystem;

UCLASS(Blueprintable)
class MYPROJECT_API ADayNightDirector : public AActor
{
	GENERATED_BODY()

public:
	ADayNightDirector();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float DayLength = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float NightLength = 75.f;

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
	bool bNight = false;
	float TimeLeft = 0.f;
	float BaseHealth = -1.f; // set on the first tick
	int32 SpawnLeft = 0;
	float SpawnTimer = 0.f;
	float SpawnInterval = 1.f;

	TArray<TWeakObjectPtr<ATurret>> Turrets;
	TWeakObjectPtr<class ADirectionalLight> Sun;
	float SunIntensity = 0.f;
	float SunScale = 1.f;
	float SunSearch = 0.f;

	void SpawnEnemy();
	void SyncTurrets(ULunarEconomySubsystem& Eco);
	void UpdateSun(float DeltaSeconds);
	void Dawn(bool bHeld);
};