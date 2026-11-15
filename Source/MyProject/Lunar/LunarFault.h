// THE LAST SWEEP - NOČNÍ PORUCHY (návrh Samuela 15. 11.): tři místa venku u základny, v noci se jedno porouchá a hráč musí ven.
//   0 ANTÉNA (satelit za halou): bez ní terminál umí jen dveře.   1 KYSLÍKOVÉ NÁDRŽE (vlevo za TECHNIKOU): základně uniká vzduch.
//   2 KABEL RTG (vpravo za VÝBAVOU): zdroj dává čtvrtinu výkonu.  Oprava: drž [E] u místa 3,5 s. Jiskry, světlo, syčení, zpráva.
//   Od 2. noci jednou za noc (40-140 s po setmění). Konzole lunar.fault break 0|1|2 / fix, test lunar.faulttest.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarFault.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarFault : public AActor
{
	GENERATED_BODY()
public:
	ALunarFault();
	virtual void Tick(float Dt) override;
	static ALunarFault* Get(const UWorld* W);
	static bool IsBroken(const UWorld* W, int32 Site);
	void Break(int32 Site);
	void Fix(int32 Site);
	void Draw(ALunarHUD* H);
	FVector SiteAt(int32 Site) const { return Sites.IsValidIndex(Site) ? Sites[Site] : FVector::ZeroVector; }
	bool bBroken[3] = { false, false, false };
	float Hold = 0.f;
	int32 Near = -1;
private:
	TArray<FVector> Sites;
	UPROPERTY() TArray<UStaticMeshComponent*> Dish;      // talíř antény (při poruše svěšený)
	UPROPERTY() TArray<UPointLightComponent*> Sparks;    // jiskry / výstražné světlo na každém místě
	bool bBuilt = false;
	int32 NightDay = -1;
	float BreakIn = -1.f, FxT = 0.f;
	void Build();
};
