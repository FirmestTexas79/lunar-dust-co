// THE LAST SWEEP - BYTOST z oblohy (SM_Leviathan, Tools/make_leviathan_blender.py): obří vznášející se postava se svatozáří,
// stejná jako vyrytý obrazec pod prachem (ALunarPlanet::GlyphAt).
//   PRŮLET: jednou za 8-14 minut venku pomalu přepluje přes oblohu (kilometry daleko, stovky metrů velká), hluboce zpívá.
//   ZA OBZOREM: v noci od 3. dne (velká událost režie) se přímo před tebou vynoří zpoza obzoru malinkého Měsíce, žlutým okem
//   na tebe chvíli zírá a zase zapadne. Konzole: lunar.sky fly|peek, test lunar.leviathantest.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarLeviathan.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ALunarLeviathan : public AActor
{
	GENERATED_BODY()
public:
	ALunarLeviathan();
	virtual void Tick(float Dt) override;
	static ALunarLeviathan* Get(const UWorld* W);
	void StartFly(bool bAhead = false);
	void StartPeek(bool bAtBase = false);
	/** Trailer: průlet po zadané Bézierově dráze (From -> Ctrl -> To); postup řídí volající přes Prog (0..80). */
	void TrailerAt(float InProg) { Prog = InProg; TickFlyer(); }
	void TrailerPath(const FVector& InFrom, const FVector& InCtrl, const FVector& InTo, const FVector& InUp);
	int32 Mode = 0;   // 0 nic, 1 průlet, 2 za obzorem
	float T = 0.f, Prog = 0.f;   // Prog: postup po dráze (při zírání zpomalí)
	/** TAJEMSTVÍ: posvítíš baterkou na letícího leviatana (1,2 s) -> zpomalí, otočí hlavu k tobě, oči se rozzáří, baterka zhasne. */
	void Notice();
	bool bNoticed = false;
	/** Stín: když přeletí před Sluncem, ztlumí slunce (DayNightDirector), 1 = nic. */
	static float SunShade;
private:
	UPROPERTY() UStaticMeshComponent* Body = nullptr;
	UPROPERTY() UStaticMeshComponent* Halo = nullptr;
	UPROPERTY() UStaticMeshComponent* Eye = nullptr;
	// průlet: článkovaný leviatan (hlava, čelist, 14 článků, 4 ploutve, ocas, svítící oči) - vlní se jako velryba
	UPROPERTY() UStaticMeshComponent* FHead = nullptr;
	UPROPERTY() UStaticMeshComponent* FJaw = nullptr;
	UPROPERTY() UStaticMeshComponent* FTail = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> FSegs;
	UPROPERTY() TArray<UStaticMeshComponent*> FFins;
	UPROPERTY() TArray<UStaticMeshComponent*> FEyes;
	FVector Ctrl = FVector::ZeroVector, Side = FVector::RightVector;
	float FScale = 14.f, Speed = 1.f, Look = 0.f, LitT = 0.f, StareT = -1.f, ShadeT = 0.f;
	void ShowFlyer(bool bOn);
	FVector PathAt(float A) const;
	void TickFlyer();
	FVector From = FVector::ZeroVector, To = FVector::ZeroVector, Up = FVector::UpVector, Face = FVector::ForwardVector;
	float FlyIn = 600.f, PeekRoll = 60.f, Len = 45.f;
	void Show(bool bOn);
	bool Frame(APawn*& Me, FVector& P, FVector& U) const;
};
