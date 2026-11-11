// THE LAST SWEEP - deník (klávesa J, journal): úkoly vlevo, zápisy vpravo. Hlavní hrdina si v něm povídá sám se sebou.
// Zápisy se odemykají podle toho, co se ve hře stalo (stav se jen čte, nic se kvůli deníku nemění); maska je v úrovni ekonomiky diary.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarDiary.generated.h"

class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarDiary : public AActor
{
	GENERATED_BODY()
public:
	ALunarDiary();
	virtual void Tick(float Dt) override;
	static ALunarDiary* Get(const UWorld* W);
	/** Kreslí deník, když je otevřený (J). True = zakryl obrazovku. */
	bool Draw(ALunarHUD* H);
	bool bOpen = false;
	int32 Mask() const;
private:
	float PollT = 1.f, Scroll = 0.f;
	bool bFirst = true;
	int32 NewestId = -1;
	bool Cond(int32 Id) const;
};
