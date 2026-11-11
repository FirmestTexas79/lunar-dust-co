// THE LAST SWEEP - úvod nové hry: dopis z personálního (psací stroj, začerněné slovo), přílet kamerou nad pólem se vzkazy
// z řídícího střediska, plynulý přechod do očí hráče v hale a pak pět kroků nápovědy dole na obrazovce.
// Stav v úrovni ekonomiky intro (0 nic, 1 po filmu, 2 hotovo) a intro_step. Mezerník (podržet) přeskočí film.
// Testy (-lunarslot) úvod nepouštějí; ručně lunar.intro, test lunar.introtest [shot].
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarIntro.generated.h"

class ALunarPlanet;
class ALunarHUD;
class ACameraActor;

UCLASS()
class MYPROJECT_API ALunarIntro : public AActor
{
	GENERATED_BODY()
public:
	ALunarIntro();
	virtual void Tick(float Dt) override;
	static ALunarIntro* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet) { Planet = InPlanet; }
	void Start();
	/** Film zakryje HUD (true), nápověda se kreslí přes něj (false). */
	bool Draw(ALunarHUD* H);
	float Time() const { return T; }
	bool InFilm() const { return T >= 0.f; }
private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	TWeakObjectPtr<ACameraActor> Cam;
	float T = -1.f, Skip = 0.f, CheckT = 1.f, StepT = 0.f, TypeT = 0.f, WakeT = 10.f;
	int32 LastChars = 0;
	bool bChecked = false;
	FVector EyeAt = FVector::ZeroVector; FRotator EyeRot = FRotator::ZeroRotator;
	void Finish();
};
