// THE LAST SWEEP - REŽIM TVŮRCE (F8): na prezentaci a ladění. Menu přes celou obrazovku (stanice 8) s tlačítky:
//   BŮH - létání (WASD + mezerník nahoru, Ctrl dolů, Shift rychle), průchod zdmi, nesmrtelnost, plný kyslík a baterka;
//   UDÁLOSTI - bytost za obzorem / průlet, Písař, klepání, kroky, výpadek proudu, zásobovací a cizí raketa, prach v hale...;
//   MÍSTA - základna, vrak, obrazec pod prachem, prach posádky, Kráter ticha, zóna zakázky; KONCE - POHŘEB, PÍSAŘ.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarGod.generated.h"

class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarGod : public AActor
{
	GENERATED_BODY()
public:
	ALunarGod();
	virtual void Tick(float Dt) override;
	static ALunarGod* Get(const UWorld* W);
	static bool IsGod(const UWorld* W);
	/** true = menu je otevřené (zakryje HUD). */
	bool Draw(ALunarHUD* H);
	bool bGod = false, bMenu = false;
	void SetGod(bool bOn);
	void Run(int32 Id);
private:
	FString LastAction;
	float LastT = 0.f;
	void Fly(float Dt);
	void TeleportTo(const FVector& Target, double Back, double Height, float Pitch);
};
