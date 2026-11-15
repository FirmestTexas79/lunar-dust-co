// THE LAST SWEEP - úkryty pro noc (modely Tools/make_hideouts_blender.py): nouzová skříň se štěrbinami, převrácený kontejner,
// převrácený vrak vozítka. E u úkrytu = zalézt dovnitř (pohled ven štěrbinou / z kontejneru / zpod vraku), E = vylézt.
// Schovaného hráče pavouci nevidí. Kdo ho viděl zalézt, přijde a úkryt rozerve. Lovící pavouk do 4,5 m tě slyší dýchat:
// mezerník = zadržet dech (bere výdrž); když dojde, zalapáš po dechu a pavouk blízko tě najde. Ve skříni buší srdce.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarHideSpot.generated.h"

class ALunarPlanet;
class ALunarHUD;
class AMyProjectCharacter;
class AEnemyUnit;

UCLASS()
class MYPROJECT_API ALunarHideSpot : public AActor
{
	GENERATED_BODY()
public:
	ALunarHideSpot();
	virtual void Tick(float Dt) override;
	/** Rozmístí všechny úkryty kolem základny (volá ekonomika při stavbě světa). */
	static void SpawnAll(UWorld* W, ALunarPlanet* Pl);
	static ALunarHideSpot* Nearest(const UWorld* W, const FVector& P, float Range);
	/** Hráčův úkryt (nebo nullptr). */
	static ALunarHideSpot* Occupied(const UWorld* W);
	/** E: zalézt do nejbližšího úkrytu / vylézt. True = E se použilo. */
	static bool UseE(UWorld* W, AMyProjectCharacter* Ch);
	/** Výzva [E] u úkrytu. */
	bool Prompt(const FVector& P, FVector& At, FString& Label) const;
	/** Překryv při schovávání (štěrbiny, tma, dech). True = zakrývá HUD. */
	bool Draw(ALunarHUD* H);
	/** Pavouk u úkrytu: vrátí true, když ho právě rozervalo (hráč je venku). */
	bool Rip(AEnemyUnit* By, float Dt);
	void Setup(int32 InType);
	void Enter(AMyProjectCharacter* Ch);
	void Exit(bool bPulled);
	FVector Front() const { return GetActorForwardVector(); }
	FVector Mouth() const;                 // kde se vylézá / kde stojí pavouk, který rve
	int32 Type = 0;                        // 0 skříň, 1 kontejner, 2 vrak
	bool bOccupied = false, bSeenEnter = false, bHoldBreath = false;
	bool bAir = true;    // vzduchová kapsa: jednou za den doplní láhev (návrh Samuela 15. 11.)
	int32 AirDay = -1;
	float Heard = 0.f, RipT = 0.f, Near = 99999.f;
private:
	UPROPERTY() class UStaticMeshComponent* Body = nullptr;
	UPROPERTY() class UStaticMeshComponent* Door = nullptr;
	UPROPERTY() class UPointLightComponent* Beacon = nullptr;
	UPROPERTY() class UAudioComponent* Heart = nullptr;
	TWeakObjectPtr<AMyProjectCharacter> Who;
	float DoorT = 0.f, DoorGoal = 0.f, T = 0.f, GaspT = 0.f, Shake = 0.f, InT = 0.f, EnterT = 0.f;
	FVector Eye() const;
};
