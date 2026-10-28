// Lunar Dust Co. - dopravní pásy na planetě. Bez mřížky: pás je kus 1 m na povrchu s vlastním směrem; stavíš kdekoliv tažením myši
// (zatáčí o 90°), konec pásu navazuje na začátek dalšího, a pás napojený z boku se zasune do hlavního (jako Factorio).
// Po pásech jedou kanystry (1 kg) a na konci vstupu stanice se prodají. Nic se neukládá (zatím).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarBelts.generated.h"

class UStaticMeshComponent;
class ALunarPlanet;
class ALunarStation;
class ULunarEconomySubsystem;
class AMyProjectCharacter;

constexpr float BeltLen = 100.f, BeltTimeS = 0.5f, BeltGap = 0.45f; // kus 1 m, sekund na kus, mezera mezi kanystry

UCLASS()
class MYPROJECT_API ALunarBelts : public AActor
{
	GENERATED_BODY()
public:
	ALunarBelts();
	virtual void Tick(float Dt) override;

	TWeakObjectPtr<ALunarPlanet> Planet;

	/** Jednou za snímek, když hráč drží pás v ruce (klávesa 7). */
	void BuildTick(APlayerController* PC, AMyProjectCharacter* Ch, ULunarEconomySubsystem* Eco, bool bHeld, bool bRemove, bool bRotate, int32 BuyN);
	void HideGhost();
	/** Položí kanystr na pás nejblíž k bodu (do 70 cm). */
	bool PutCanister(const FVector& Aim);
	/** Pás, jehož konec je u bodu P, doveze zboží do stanice. */
	void AddSink(const FVector& P, ALunarStation* S) { Sinks.Add({ P, S }); }
	/** Postaví kus pásu (přichytí na povrch, propojí se sousedy). Vrací index. */
	int32 AddSeg(const FVector& WorldPos, const FVector& Dir);

private:
	struct FItem { float P; UStaticMeshComponent* M; };
	struct FSeg { FVector Pos, Dir, Up; int32 Next = -1; float T = 0.f; TArray<FItem> Items; UStaticMeshComponent* Mesh = nullptr; bool bAlive = true; };
	struct FSink { FVector P; TWeakObjectPtr<ALunarStation> S; };
	TArray<FSeg> Segs;
	TArray<FSink> Sinks;
	int32 LastId = -1, BuildRot = 0;
	UPROPERTY() UStaticMeshComponent* Ghost = nullptr;
	bool bGhostTinted = false;

	FVector Front(const FSeg& S) const { return S.Pos + S.Dir * (BeltLen * 0.5f); }
	FVector Back(const FSeg& S) const { return S.Pos - S.Dir * (BeltLen * 0.5f); }
	void Snap(const FVector& P, FVector& OutPos, FVector& OutUp) const;
	bool CanAccept(const FSeg& S, float T) const;
	void AddItem(FSeg& S, float T, UStaticMeshComponent* M);
	void Place(FItem& It, const FSeg& S);
	void Remove(int32 Id);
	void Link(int32 Id);
	int32 Nearest(const FVector& P, float MaxDist, float& OutT) const;
};
