// THE LAST SWEEP - rádiová stanice v hale a ranní hovory „správy stanice“ (jako ve Firewatch). Každé ráno se ozve Tomáš,
// dá úkol a postupně se prořekne: je to mrtvý správce posádky, která tu byla před tebou (ten z kazet). Hlas ElevenLabs (VO_Call_1-8).
// E u stanice = záznamy: všechny přijaté hovory podle dne a nalezené kazety, šipky / myš vybírají, Enter / klik přehraje.
// Stav: úroveň calls = počet přijatých hovorů, call_day = den posledního, hid = hráč se někdy schoval, radio_tapes = kazeta přehrána.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarRadio.generated.h"

class ALunarPlanet;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarRadio : public AActor
{
	GENERATED_BODY()
public:
	ALunarRadio();
	virtual void Tick(float Dt) override;
	static ALunarRadio* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);
	bool Prompt(const FVector& P, FVector& At, FString& Label) const;
	bool Use(const FVector& P);
	/** Titulky hovoru a panel záznamů. True = panel zakrývá HUD. */
	bool Draw(ALunarHUD* H);
	/** Úkol z posledního hovoru (pro deník): text, splněno. False = zatím žádný hovor. */
	static bool CurrentTask(const UWorld* W, FString& Text, FString& Hint, bool& bDone);
	void Call(int32 I);           // test: hned přehraje hovor I (0-7)
	/** Konec SPRÁVCE: po 7. hovoru jde v záznamech [P] převzít směnu. Test: lunar.radiotest end. */
	void StartEnd();
	bool IsEnding() const { return EndStart > 0.0; }
	/** Ukončit konec bez načtení úrovně (test před vypnutím): ztišit hlas, zrušit pauzu. */
	void StopEnd();
	bool bOpen = false;
	bool bTestEnd = false;       // test: konec nenačítá úroveň
private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	UPROPERTY() class UAudioComponent* Voice = nullptr;
	UPROPERTY() class UPointLightComponent* Lamp = nullptr;
	UPROPERTY() class UStaticMeshComponent* Screen = nullptr;
	int32 LastDay = -1, Sel = 0, Playing = -1, EndPhase = 0;
	float ReactT = -1.f, EndPhaseAt = 0.f;
	double EndStart = 0.0;
	void React();
	bool DrawEnd(ALunarHUD* H);
	double ClosedAt = -10.0;
	float RingT = -1.f, SubT = 0.f, T = 0.f, DayT = 0.f;
	FString Sub;
	struct FRec { FString Name, Title, Text; int32 Day; };
	void Records(TArray<FRec>& Out) const;
	void PlayRec(const FRec& R);
};
