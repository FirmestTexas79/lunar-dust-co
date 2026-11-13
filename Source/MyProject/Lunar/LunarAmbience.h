// THE LAST SWEEP - atmosféra (liminal space): všechno, co dělá prázdnou základnu a mrtvý Měsíc tísnivými.
//   Zvuky prostředí: v základně bzučení zářivek (z jejich míst) a hučení vzduchotechniky, venku dech ve skafandru.
//   Kroky hráče: tvrdá podlaha v základně, prach venku.
//   Ozvěny: v prázdné základně se občas ozve něco z jiné místnosti (kroky, klepání, vrzání konstrukce, dveře, šepot, šum
//     vysílačky); v noci častěji a šepot jen v noci. Venku v noci občas zasténá kov základny.
//   Blikání: občas zakolísá jedna zářivka (krátké cvakání a bzučení).
//   Obraz: zrno, vinětace, lehká barevná vada; v základně zelenavé zářivkové světlo, venku studené a odbarvené.
// Zvuky jsou z ElevenLabs (Tools/import_audio.py, LUNAR_AUDIO=C:\dev\audio_amb): SFX_Amb_*, SFX_Step_Hard_1-4, SFX_Step_Dust_1-4.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarAmbience.generated.h"

class ALunarPlanet;
class UAudioComponent;
class UPostProcessComponent;
class ULocalLightComponent;

UCLASS()
class MYPROJECT_API ALunarAmbience : public AActor
{
	GENERATED_BODY()
public:
	ALunarAmbience();
	virtual void Tick(float Dt) override;
	void Init(ALunarPlanet* InPlanet);
	static ALunarAmbience* Get(const UWorld* W);
	/** KRÁTER TICHA: zóna, kde zmizí veškerý zvuk a prach je za trojnásobek. */
	static bool InSilence(const UWorld* W, const FVector& P);
	/** Střed Kráteru ticha na povrchu (Písařův konec). */
	static FVector CraterCenter(const UWorld* W);
	static FVector SilenceDir() { return FVector(-0.82, 0.25, 0.51).GetSafeNormal(); }
	float Silence = 0.f;
	/** Zatmění Slunce: jednou za hru od 10. dne, 3 minuty (EclipseT = zbývá). Test: lunar.eclipse. */
	float EclipseT = 0.f;
	void StartEclipse();
	bool bEclEm = false;
	bool bSilentIn = false;
	/** Test: hned teď přehraje ozvěnu / blikání. */
	FString TestPhantom() { PhantomT = 0.f; return Phantom(true); }
	void TestFlicker() { FlickerT = 0.f; }
	float Indoor() const { return In; }
private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	UPROPERTY() UAudioComponent* BaseTone = nullptr;
	UPROPERTY() UAudioComponent* Suit = nullptr;
	UPROPERTY() TArray<UAudioComponent*> Fluoro;
	UPROPERTY() UPostProcessComponent* Grade = nullptr;
	float In = 1.f, PhantomT = 40.f, FlickerT = 25.f, StepDist = 0.f, Flick = -1.f;
	TWeakObjectPtr<ULocalLightComponent> FlickLight;
	float FlickBase = 0.f;
	FString Phantom(bool bForce);
	void TickFlicker(float Dt);
	void TickSteps(class ACharacter* Me, bool bInside, float Dt);
};
