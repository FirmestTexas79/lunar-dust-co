// Lunar Dust Co. - dopravní pásy na planetě. Bez mřížky: kus pásu měří 1 m a má vlastní směr; stavba tažením (zelená "žížala" s cenou),
// zatáčka je samostatný kus (SM_BeltCurveL/R), pás napojený z boku se zasune do hlavního (Factorio). Po pásech jedou tankery (po 1 kg)
// a na vstupu stanice se prodají. Kusy pásů se ukládají (zboží na pásech ne).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarBelts.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ALunarPlanet;
class ALunarStation;
class ULunarEconomySubsystem;
class AMyProjectCharacter;

constexpr float BeltLen = 100.f, BeltTimeS = 0.5f, BeltGap = 0.6f; // kus 1 m, sekund na kus, rozestup kanystrů (50 cm široké)
constexpr double BeltPrice = 20.0;                                    // kreditů za kus
constexpr double PressPrice = 500.0;                                  // lis na cihly (Curve == 2)
constexpr float PressTimeS = 3.f;                                     // sekund na jeden tanker
constexpr double BrickMult = 2.0;                                     // cihla se vykupuje za dvojnásobek prachu v ní
constexpr double ContainerPrice = 800.0, ContainerCap = 250.0;        // prachový kontejner (Curve == 3): kg uvnitř
constexpr double TankerKg = 1.0;                                      // jeden tanker na pásu

UCLASS()
class MYPROJECT_API ALunarBelts : public AActor
{
	GENERATED_BODY()
public:
	ALunarBelts();
	virtual void Tick(float Dt) override;

	TWeakObjectPtr<ALunarPlanet> Planet;

	/** Jednou za snímek v režimu stavění pásu: náhled, tažení "žížaly", položení při puštění LMB, PMB bourá, R otáčí. */
	void BuildTick(APlayerController* PC, AMyProjectCharacter* Ch, ULunarEconomySubsystem* Eco, bool bPressed, bool bHeld, bool bReleased, bool bRemove, bool bRotate);
	void HideGhost();
	/** Položí kanystr na pás nejblíž k bodu (do 70 cm). */
	bool PutCanister(const FVector& Aim, double Kg = TankerKg);
	/** Hráč sebere tanker (ne cihlu) z pásu do 1,2 m od bodu Aim (zem pod pohledem); vrátí kg, které se vešly do batohu (Room). */
	double TakeCanister(const FVector& Aim, double Room);
	/** Pás, jehož konec je u bodu P, doveze zboží do stanice. */
	/** Out = směr ven ze stanice (pás jede opačně); na vstup se při stavbě přichytí. */
	void AddSink(const FVector& P, ALunarStation* S, const FVector& Out) { Sinks.Add({ P, S, Out }); }
	/** Postaví kus pásu (přichytí na povrch, propojí se sousedy). Curve: 0 rovně, +1 zahýbá doprava, -1 doleva, 2 lis, 3 kontejner. */
	int32 AddSeg(const FVector& WorldPos, const FVector& Dir, int32 Curve = 0);

	/** Test: postaví pás jako hráč tažením od From (směr Dir) k Aim, včetně dorovnání boční odbočky. */
	void TestBuild(const FVector& From, const FVector& Dir, const FVector& Aim);
	/** Zboří všechny kusy (pro testy). */
	void Clear() { for (int32 I = 0; I < Segs.Num(); ++I) { if (Segs[I].bAlive) { Remove(I); } } }
	void Export(TArray<FVector>& OutPos, TArray<FVector>& OutDirs, TArray<int32>& OutCurve, TArray<float>& OutStore) const;
	void Import(const TArray<FVector>& InPos, const TArray<FVector>& InDir, const TArray<int32>& InCurve, const TArray<float>& InStore);

	/** Prachový kontejner (válec: železný sokl, skleněná nádrž): hráč do něj vysype prach (E), roboti taky; když z něj vede pás,
	 *  posílá na něj tankery po 1 kg. Pás, který do kontejneru vede, ho naopak plní. Id = index kusu. */
	int32 ContainerOf(const UPrimitiveComponent* C) const;
	int32 ContainerNear(const FVector& P, float MaxDist) const;
	double ContainerFree(int32 Id) const { return Segs.IsValidIndex(Id) && Segs[Id].bAlive && IsContainer(Segs[Id]) ? ContainerCap - Segs[Id].Store : 0.0; }
	double ContainerAdd(int32 Id, double Kg);
	/** Noc: pavouk žere prach z kontejneru; vrátí snědené kg. */
	double ContainerTake(int32 Id, double Kg) { if (!Segs.IsValidIndex(Id) || !Segs[Id].bAlive || !IsContainer(Segs[Id])) { return 0.0; } const double Ok = FMath::Clamp(Kg, 0.0, Segs[Id].Store); Segs[Id].Store -= Ok; return Ok; }
	double ContainerStore(int32 Id) const { return Segs.IsValidIndex(Id) && Segs[Id].bAlive && IsContainer(Segs[Id]) ? Segs[Id].Store : 0.0; }
	void ContainerIds(TArray<int32>& Out) const { for (int32 I = 0; I < Segs.Num(); ++I) { if (Segs[I].bAlive && IsContainer(Segs[I])) { Out.Add(I); } } }
	FVector ContainerPos(int32 Id) const { return Segs.IsValidIndex(Id) ? Segs[Id].Pos : FVector::ZeroVector; }
	FVector ContainerUp(int32 Id) const { return Segs.IsValidIndex(Id) ? Segs[Id].Up : FVector::UpVector; }
	/** Popisky kontejnerů pro HUD (bod nad kontejnerem, text). */
	void ContainerLabels(TArray<TPair<FVector, FString>>& Out) const;
	/** Bod je do R cm od pásu nebo lisu (kontejnery ne: kolem nich roboti uklízejí). Pro objíždění robotů. */
	bool NearBelt(const FVector& P, float R) const { for (const FSeg& S : Segs) { if (S.bAlive && !IsContainer(S) && FVector::Dist(P, S.Pos) < R + S.Len * 0.5f) { const FVector D = P - S.Pos; if (FMath::Abs(FVector::DotProduct(D, S.Dir)) < S.Len * 0.5f + R && FMath::Abs(FVector::DotProduct(D, FVector::CrossProduct(S.Up, S.Dir).GetSafeNormal())) < 45.f + R) { return true; } } } return false; }
	int32 Count() const { int32 N = 0; for (const FSeg& S : Segs) { N += S.bAlive ? 1 : 0; } return N; }

private:
	struct FItem { float P; UStaticMeshComponent* M; double Kg; bool bBrick = false; };
	struct FSeg
	{
		FVector Pos = FVector::ZeroVector, Dir = FVector::ForwardVector, Up = FVector::UpVector;
		float Len = BeltLen;  // délka rovného kusu (poslední kus boční odbočky se zkrátí/prodlouží, aby dosedl na hlavní pás)
		int32 Curve = 0;      // 0 rovně; +-1 zatáčka (vstup po Dir, výstup bokem); 2 = lis (vstup vzadu, výstup vpředu, přepracuje tanker na cihlu)
		float Work = 0.f;     // lis: sekundy práce na aktuálním tankeru; kontejner: odpočet do dalšího tankeru
		double Store = 0.0;   // kontejner: kg prachu uvnitř
		float Idle = 0.f;     // kontejner: sekundy od posledního přísunu (zbytek pod 1 kg pustí až po chvíli)
		TArray<UStaticMeshComponent*> Extra; UStaticMeshComponent* Fill = nullptr; // kontejner: sklo, žebra, víko; prach uvnitř
		int32 Next = -1; float T = 0.f;
		TArray<FItem> Items; UStaticMeshComponent* Mesh = nullptr; bool bAlive = true; bool bOk = true;
	};
	struct FSink { FVector P; TWeakObjectPtr<ALunarStation> S; FVector Out; };
	TArray<FSeg> Segs;
	TArray<FSink> Sinks;
	TArray<UStaticMeshComponent*> GhostPool;
	UPROPERTY() UMaterialInstanceDynamic* GhostMat[2] = { nullptr, nullptr };
	int32 BuildRot = 0;
	bool bDragging = false;
	bool bRev = false;             // stavba proti směru jízdy (od vstupu stanice / od začátku pásu)
	FVector RevBack = FVector::ZeroVector, RevDir = FVector::ForwardVector;
	FSeg Anchor;

	static bool IsCurved(const FSeg& S) { return S.Curve == 1 || S.Curve == -1; }
	static bool IsPress(const FSeg& S) { return S.Curve == 2; }
	static bool IsContainer(const FSeg& S) { return S.Curve == 3; }
	UStaticMeshComponent* NewTanker();
	void ContainerTick(int32 Id, float Dt);
	static FVector OutDir(const FSeg& S) { return IsCurved(S) ? (FVector::CrossProduct(S.Up, S.Dir).GetSafeNormal() * S.Curve) : S.Dir; }
	static FVector Front(const FSeg& S) { return S.Pos + OutDir(S) * (S.Len * 0.5f); }
	static FVector Back(const FSeg& S) { return S.Pos - S.Dir * (S.Len * 0.5f); }
	/** Poslední kus plánu míří bokem na rovný pás: délku dorovná tak, aby čelem dosedl k jeho boku (odbočka se pak zasune). */
	void SnapSideJoin(TArray<FSeg>& Plan) const;
	void Snap(const FVector& P, FVector& OutPos, FVector& OutUp) const;
	FSeg MakeSeg(const FVector& P, const FVector& D, int32 Curve) const;
	FSeg NextSeg(const FSeg& From, int32 Curve) const; // kus za "From" (rovně nebo zatáčka)
	void MakePlan(const FSeg& Start, const FVector& Aim, int32 MaxN, TArray<FSeg>& Out) const;
	bool AtSink(const FVector& P) const { for (const FSink& K : Sinks) { if (FVector::Dist(P, K.P) < 60.f) { return true; } } return false; }
	static bool Overlaps(const FSeg& A, const FSeg& B);
	bool CanAccept(const FSeg& S, float T) const;
	void AddItem(FSeg& S, float T, UStaticMeshComponent* M, double Kg);
	void Place(FItem& It, const FSeg& S);
	void Remove(int32 Id);
	void Link(int32 Id);
	int32 Nearest(const FVector& P, float MaxDist, float& OutT) const;
	void ShowPlan(const TArray<FSeg>& Plan, bool bOk);
};
