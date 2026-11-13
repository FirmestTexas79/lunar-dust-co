// THE LAST SWEEP - REŽIE HORORU: jeden měřák napětí (0-1) rozhoduje, kdy smí přijít strašení, ať noc „dýchá“:
//   KLID (napětí roste) -> NAPĚTÍ (smí drobnosti: silueta, škrábání, dveře, výpadek kamery) -> VRCHOL (smí jedna velká věc:
//   Písař, klepání na komoru, výpadek proudu) -> ODDECH (2-3 min nic, napětí na nule). Žádné shluky, žádná hluchá místa.
//   Napětí roste v noci, rychleji když jsi venku, máš otevřeno nebo ti dochází kyslík. Velkých věcí za noc: den 1-2 žádná,
//   den 3-5 jedna až dvě, pak dvě až tři. Systémy se ptají ALunarDread::Ask(); bez režiséra (testy, menu) platí staré chování.
//   Konzole: lunar.dread (ladicí panel), lunar.dread peak (napětí na vrchol).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarDread.generated.h"

class ALunarHUD;

enum class EDread : uint8 { Minor, Major };

UCLASS()
class MYPROJECT_API ALunarDread : public AActor
{
	GENERATED_BODY()
public:
	ALunarDread();
	virtual void Tick(float Dt) override;
	static ALunarDread* Get(const UWorld* W);
	/** Smí teď přijít událost? true = ano a započítá se (napětí klesne, začne oddech). */
	static bool Ask(const UWorld* W, EDread Kind, const TCHAR* What);
	/** Ladicí panel (lunar.dread). */
	void Draw(ALunarHUD* H);
	float Tension = 0.f, Relax = 0.f, MinorCool = 0.f;
	int32 Majors = 0, MajorCap = 0, Minors = 0, NightDay = -1;
	bool bDebug = false;
	FString Last;
	const TCHAR* PhaseName() const;
};
