// THE LAST SWEEP - PRACH V ZÁKLADNĚ: každý návrat zvenku zanese do haly trochu prachu (a otevřeným vchodem ho fouká dovnitř).
// Na 14 místech hlavně kolem vchodu roste: poprašek -> malé hromádky -> hromady. Hodně prachu ucpává filtry: základna bere víc
// proudu a rafinérie jede pomaleji. Uklidit ho jde kterýmkoli nástrojem (míříš na podlahu). Ukládá se do úrovní hd_*.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarHomeDust.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ALunarHomeDust : public AActor
{
	GENERATED_BODY()
public:
	ALunarHomeDust();
	virtual void Tick(float Dt) override;
	static ALunarHomeDust* Get(const UWorld* W);
	/** Ucpání filtrů 0-1 (průměr prachu v hale). */
	static float Clog(const UWorld* W);
	/** Vysávání v hale: kg prachu (0 = míří jinam). */
	double Suck(const FVector& ViewLoc, const FVector& ViewDir, double Reach, double MaxKg, float Dt, FVector& Hit);
	void Fill(float A);
	static constexpr int32 N = 14;
	float Amt[N] = { 0 };
private:
	UPROPERTY() TArray<UStaticMeshComponent*> Flat;
	UPROPERTY() TArray<UStaticMeshComponent*> Mini;
	UPROPERTY() TArray<UStaticMeshComponent*> Heap;
	FVector Spot[N];
	bool bBuilt = false, bLoaded = false, bWasIn = true, bWarned = false;
	float SaveT = 0.f;
	int32 Shown[N];
	void Build();
	void Refresh(int32 I);
};
