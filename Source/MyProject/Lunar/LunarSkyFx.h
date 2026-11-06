// THE LAST SWEEP - události na obloze: hvězdný déšť (husté padající hvězdy) a déšť meteoritů (dopadají kolem hráče, úlomky jdou sebrat).
// Kdy a jak dlouho rozhoduje Blueprint BP_EventDirector (graf OnEventStarted / OnEventEnded), tady je jen vzhled a pohyb.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarSkyFx.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ALunarSkyFx : public AActor
{
	GENERATED_BODY()

public:
	ALunarSkyFx();
	virtual void Tick(float Dt) override;

	/** Najde nebo vytvoří jediný ALunarSkyFx ve světě. */
	static ALunarSkyFx* Get(UWorld* World);

	/** Density = kolik hvězd letí současně (husté = 200 a víc). */
	void StartStars(float Duration, int32 Density);
	void StopStars();
	/** Count meteoritů dopadne během Duration sekund do 15-60 m od hráče. */
	void StartMeteors(int32 Count, float Duration);

	bool IsStarShowerOn() const { return StarsLeft > 0.f; }
	int32 DebugMeteors() const { return Meteors.Num(); }
	int32 DebugShards() const { return Shards.Num(); }

private:
	struct FStar { FVector Dir, Axis; float Speed = 0.f, Age = 0.f, Life = 0.f, Width = 1.f; bool bLive = false; };
	struct FMeteor { FVector From, To; float Delay = 0.f, T = 0.f, Fall = 2.2f; UStaticMeshComponent* Rock = nullptr; UStaticMeshComponent* Tail = nullptr; };
	struct FShard { UStaticMeshComponent* C = nullptr; float Spin = 0.f; };

	UPROPERTY() UInstancedStaticMeshComponent* Streaks = nullptr;
	TArray<FStar> Stars;
	FVector Radiant = FVector::UpVector;   // bod na obloze, ze kterého hvězdy "vylétají" (jako u skutečných rojů)
	float StarsLeft = 0.f, SpawnCarry = 0.f;
	int32 Wanted = 0;
	TArray<FMeteor> Meteors;
	TArray<FShard> Shards;

	bool PlayerFrame(FVector& Eye, FVector& Up, FVector& Center) const;
	void TickStars(float Dt);
	void TickMeteors(float Dt);
	UStaticMeshComponent* Part(const TCHAR* Mesh, const FVector& Scale, const FLinearColor& Col, float Glow);
};
