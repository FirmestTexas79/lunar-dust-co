// Lunar Dust Co. - random events (solar storm, meteorite).
// C++ does the work; the Blueprint child BP_EventDirector reacts to OnEventStarted / OnEventEnded (UMG message, sound, effects).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/TimerHandle.h"
#include "EventDirector.generated.h"

UENUM(BlueprintType)
enum class ELunarEvent : uint8
{
	SolarStorm UMETA(DisplayName = "Solar storm (drones slowed)"),
	Meteorite UMETA(DisplayName = "Meteorite (extra dust in a zone)")
};

UCLASS(Blueprintable)
class MYPROJECT_API AEventDirector : public AActor
{
	GENERATED_BODY()

public:
	AEventDirector();
	virtual void BeginPlay() override;

	/** Pause between two random events, seconds (random in this range). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	float MinInterval = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	float MaxInterval = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	float StormDuration = 15.f;

	/** Drone income multiplier during a storm (1 = no effect). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	double StormAutoScale = 0.3;

	/** Share of a zone's full dust stock a meteorite adds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	double MeteoriteDustFraction = 0.5;

	/** How long the built-in HUD line stays up for events without a duration (meteorite). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	float MessageSeconds = 6.f;

	/** Starts an event now (also used by the console command lunar.event storm|meteor). */
	UFUNCTION(BlueprintCallable, Category = "Events")
	void TriggerEvent(ELunarEvent Type);

	/** Implement in Blueprint: show a message, play a sound, tint the sky... Message is already in Czech. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Events")
	void OnEventStarted(ELunarEvent Type, const FText& Message, float Duration);

	UFUNCTION(BlueprintImplementableEvent, Category = "Events")
	void OnEventEnded(ELunarEvent Type);

private:
	// Timers instead of Tick: nothing here needs to run every frame.
	FTimerHandle NextEventTimer;
	FTimerHandle StormEndTimer;

	void ScheduleNext();
	void TriggerRandom();
	void EndStorm();
};
