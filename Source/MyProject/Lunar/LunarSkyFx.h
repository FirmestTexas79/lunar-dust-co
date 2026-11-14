// THE LAST SWEEP - události na obloze: hvězdný déšť (husté padající hvězdy), déšť meteoritů (dopadají kolem hráče, úlomky jdou sebrat;
// občas přiletí velký meteorit, rozlomí se a v puklině je tajemství) a prachová bouře (prach ve vzduchu, nažloutlý obraz).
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
	void StartMeteors(int32 Count, float Duration, float BigChance = 0.f);
	/** METEORICKÝ ROJ (velká událost): siréna a odpočet Warn s, pak 70 s padají velké kameny. Venku zraní a otřesou obrazem,
	 *  část míří na hráče. V bezpečí je jen základna, garáž a úkryt (E). Potom venku leží cenné úlomky. lunar.roj */
	void StartRoj(float Warn = 40.f);
	bool IsRojOn() const { return RojWarn > 0.f || RojLeft > 0.f; }
	/** Velký meteorit: padá pomalu z výšky 40-70 m od hráče, po dopadu zůstane rozlomený model se svítící puklinou. */
	void StartBigMeteor();
	/** Prachová bouře: prach ve vzduchu (víc u země), vítr v nárazech, nažloutlý obraz. Intensity 0..1+. */
	void StartDustStorm(float Duration, float Intensity);
	void StopDustStorm();
	bool IsDustStormOn() const { return StormLeft > 0.f; }

	bool IsStarShowerOn() const { return StarsLeft > 0.f; }
	int32 DebugMeteors() const { return Meteors.Num(); }
	int32 DebugShards() const { return Shards.Num(); }
	bool DebugBigLanded() const { return BigRock != nullptr; }
	FVector DebugBigAt() const;
	float DebugStormAlpha() const { return StormAlpha; }
	/** Houba v puklině dopadlého velkého meteoritu (null = žádná nebo už sebraná). */
	const UStaticMeshComponent* GetShroom() const { return Shroom; }
	/** E u meteoritu (do 4,5 m od houby): sebere ji, doma se objeví na poličce vzorků. */
	bool PickShroom(const FVector& PlayerPos);

private:
	struct FStar { FVector Dir, Axis; float Speed = 0.f, Age = 0.f, Life = 0.f, Width = 1.f; bool bLive = false; };
	struct FMeteor { FVector From, To; float Delay = 0.f, T = 0.f, Fall = 2.2f, Size = 1.f; UStaticMeshComponent* Rock = nullptr; UStaticMeshComponent* Tail = nullptr; };
	struct FShard { UStaticMeshComponent* C = nullptr; float Spin = 0.f; };

	UPROPERTY() UInstancedStaticMeshComponent* Streaks = nullptr;
	TArray<FStar> Stars;
	FVector Radiant = FVector::UpVector;   // bod na obloze, ze kterého hvězdy "vylétají" (jako u skutečných rojů)
	float StarsLeft = 0.f, SpawnCarry = 0.f;
	int32 Wanted = 0;
	TArray<FMeteor> Meteors;
	TArray<FShard> Shards;
	float RojWarn = 0.f, RojLeft = 0.f, RojSpawn = 0.f, RojIn = 1200.f, RojBase = 0.f, ShakeT = 0.f, RojHunt = 0.f;
	FVector RojSide = FVector::ForwardVector;
	void TickRoj(float Dt);
	void AddRock(const FVector& To, const FVector& Up, float Size);
	bool Exposed(const FVector& Eye) const;   // hráč venku a ne v úkrytu

	// prachová bouře: zrnka (protáhlá, letí s větrem) a chuchvalce u země (velké měkké koule, drží se nízko)
	struct FMote { FVector P; float H = 0.f, Size = 1.f, Speed = 1.f, Op = 1.f; bool bHaze = false; };
	UPROPERTY() UInstancedStaticMeshComponent* Dust = nullptr;
	TArray<FMote> Motes;
	float StormLeft = 0.f, StormAlpha = 0.f, StormPower = 1.f, StormT = 0.f;
	float Indoor = 0.f; // 0 venku, 1 v základně / garáži (bouře dovnitř nefouká)
	FVector WindRef = FVector::ForwardVector;
	void TickStorm(float Dt);
	void PlaceMote(FMote& M, const FVector& Eye, const FVector& Up, const FVector& Ctr, const FVector& Wind, bool bUpwind);

	// velký meteorit
	struct FBig { FVector From, To; float T = 0.f, Fall = 6.5f, Puff = 0.f; UStaticMeshComponent* Rock = nullptr; UStaticMeshComponent* Tail = nullptr; };
	TArray<FBig> Bigs;
	UPROPERTY() UStaticMeshComponent* BigRock = nullptr;
	UPROPERTY() UStaticMeshComponent* Shroom = nullptr;
	bool bSecretSeen = false;
	FVector SecretAt = FVector::ZeroVector;
	void TickBig(float Dt, const FVector& Eye, const FVector& Ctr);
	void LandBig(const FVector& At, const FVector& Ctr);

	bool PlayerFrame(FVector& Eye, FVector& Up, FVector& Center) const;
	void TickStars(float Dt);
	void TickMeteors(float Dt);
	UStaticMeshComponent* Part(const TCHAR* Mesh, const FVector& Scale, const FLinearColor& Col, float Glow);
};
