// THE LAST SWEEP - kapitola „DEN 1 / O 212 DNÍ DŘÍV“: odemkne se v hlavním menu po kterémkoli konci.
//   Hraješ za Tomáše v první den jeho směny: základna je nová (bez opotřebení a serepetiček), posádka žije.
//   Úkoly: ohlásit se Petrovi u vitríny, Mirkovi v garáži, Lence v kapsli 7 a vysypat prach do přijímače.
//   Pak zazvoní zvon, posádka jeden po druhém zmizí, Tomáš ztichne, tma, „O 212 DNÍ POZDĚJI“, titulky a návrat do menu.
//   Hlasy VO_D1_Tomas_1/2, VO_D1_Petr, VO_D1_Mirek, VO_D1_Lenka (ElevenLabs). Hraje se v pozici 7 (vždy načisto).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarDayOne.generated.h"

class ALunarPlanet;
class ALunarHUD;
class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ALunarDayOne : public AActor
{
	GENERATED_BODY()
public:
	ALunarDayOne();
	virtual void Tick(float Dt) override;
	static ALunarDayOne* Get(const UWorld* W);
	static bool IsActive(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);
	/** HUD: úkoly, jména posádky, závěrečná tma a titulky. True = zakrývá HUD. */
	bool Draw(ALunarHUD* H);
	/** Menu: kapitolu spustit po načtení pozice 7. */
	static bool bPending;
	/** Odemčeno (kterýkoli konec). */
	static bool Unlocked();
	void Begin();
	bool bActive = false;
	int32 Phase = 0;              // 0 hra, 1 zvon, 2 tma a titulky
	float T = 0.f, EndT = 0.f;
	bool bTestNoEnd = false;
private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	struct FCrew { FString Name, Snd, Task; FVector At; bool bMet = false; UStaticMeshComponent* Mesh = nullptr; };
	TArray<FCrew> Crew;
	UPROPERTY() TArray<UStaticMeshComponent*> Bodies;
	double Dust0 = 0.0;
	bool bDust = false;
	float VoiceT = 3.f, Sub = 0.f;
	FString SubText;
	void Say(const TCHAR* Snd, const FString& Text, const FVector* At = nullptr);
	/** Stanoviště posádky: Petr (vitrína), Mirek (garáž), Lenka (kapsle 7), Tomáš (rádio). */
	bool CrewSpots(FVector Out[4], float OutYaw[4]) const;
	/** OZVĚNY: po nalezení obou věcí člověka ze Ztrát a nálezů se v noci na jeho místě objeví (Puppet Combo panák),
	 *  opakuje poslední chvíli svého života a při přiblížení se rozpadne v prach. Jednou na osobu (úroveň echo). */
	void TickEchoes(float Dt, class ULunarEconomySubsystem* Eco);
	struct FEcho { UStaticMeshComponent* Mesh = nullptr; FVector At = FVector::ZeroVector; float Yaw = 0.f, T = 0.f, Gone = -1.f; };
	FEcho Echo[4];
	float EchoScan = 0.f;
public:
	/** Test: ukáže ozvěnu I hned (ignoruje noc a nálezy). */
	void ForceEcho(int32 I);
private:
};
