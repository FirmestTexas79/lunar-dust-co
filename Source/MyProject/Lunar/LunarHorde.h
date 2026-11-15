// THE LAST SWEEP - HORDA (návrh Samuela 15. 11.): od 3. noci jednou za noc (když dovolí režie hororu) přejde plání dlouhá řada
// pavouků jako Orkové k Železnému pasu, vedou je bledí pavouci se světluškou. Jde kolem základny ve vzdálenosti ~70 m,
// takže hráč venku musí do úkrytu. Kdo hráče uvidí (světluška ho osvětlí = vidí ho všichni), ten ho loví.
// Konzole lunar.horde, test lunar.hordetest.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarHorde.generated.h"

UCLASS()
class MYPROJECT_API ALunarHorde : public AActor
{
	GENERATED_BODY()
public:
	ALunarHorde();
	virtual void Tick(float Dt) override;
	static ALunarHorde* Get(const UWorld* W);
	/** Near: start blíž (test). */
	void Start(bool bNear = false);
	FVector Dir = FVector::ForwardVector, Side = FVector::RightVector;
	float Off = 0.f;
	/** Pavouk z hordy padl. Padnou-li všichni (i světlušky), achievement „Konec pochodu“. */
	void NoteKill();
	int32 Alive = 0, Killed = 0;
private:
	int32 NightDay = -1;
	float StartIn = -1.f, MarchT = 0.f, RumbleT = 2.f;
};
