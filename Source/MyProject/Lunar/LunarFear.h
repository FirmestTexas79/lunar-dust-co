// THE LAST SWEEP - drobný horor, který řídí režie (ALunarDread):
//   ZVUK: tep srdce při vysokém napětí, kroky za zády (vždy z místa, kam se nedíváš), před velkou událostí ztichne
//     ambient (ticho před bouří, slyšíš jen svůj dech ve skafandru; dech zrychluje se strachem - LunarAmbience).
//   SVĚTLO: svítilna v noci občas zabliká, při velké události na pár vteřin zhasne. Venku stojí 4 nabíjecí sloupky
//     (baterie svítilny a magnetu), ale každou noc některý nefunguje.
//   SYSTÉMY LŽOU: detektor pípá u věci, která tam není; mapa M ukáže v základně druhého zametače; terminál hlásí 2 osoby.
//   SMRT: kde padneš, zůstane hromádka tvého prachu (kartáčkem ji najdeš). Probudíš se jako další zametač (212, 213, ...).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarFear.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarFear : public AActor
{
	GENERATED_BODY()
public:
	ALunarFear();
	virtual void Tick(float Dt) override;
	static ALunarFear* Get(const UWorld* W);
	void Draw(ALunarHUD* H);
	/** Násobek svítivosti svítilny (0 = zhasla, bliká). */
	static float FlashMul(const UWorld* W);
	/** Režie pustila velkou událost: svítilna na chvíli zhasne. */
	static void OnMajor(const UWorld* W);
	/** Hráč padl: na místě zůstane jeho prach, další zametač má číslo o jedno vyšší. */
	static void OnDeath(const UWorld* W, const FVector& At);
	/** Číslo současného zametače (212 + počet smrtí). */
	static int32 Sweeper(const UWorld* W);
	float LieMap = 0.f, LieTerm = 0.f;   // lže mapa / terminál (zbývá s)
	void TestEvent(int32 Kind);
private:
	struct FPost { FVector Pos; FVector Up; bool bDead = false; UStaticMeshComponent* Box = nullptr; UPointLightComponent* Light = nullptr; };
	TArray<FPost> Posts;
	UPROPERTY() TArray<UStaticMeshComponent*> PostMeshes;
	UPROPERTY() TArray<UPointLightComponent*> PostLights;
	UPROPERTY() UAudioComponent* Heart = nullptr;
	struct FPile { FVector P; int32 Total = 0; int32 Slot = 0; };
	TArray<FPile> Piles;
	bool bInit = false, bPainted = false, bWasDark = false;
	float GlitchT = 0.f, BlackT = 0.f, RollT = 20.f, PileCheck = 1.f, ChargeShow = 0.f;
	int32 ChargeAt = -1;
	void Init();
	void SetPost(FPost& P, bool bDead);
	bool Fire(int32 Kind, class APawn* Me);
};
