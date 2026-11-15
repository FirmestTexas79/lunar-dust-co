// THE LAST SWEEP - automat v hale u zadní zdi (model SM_Vending z Tools/make_base_blender.py).
//   Před automatem se vznáší hologram toho, co právě nabízí (náboje, lékárnička, prášky na hlavu). E = koupit.
//   Švih páčidlem do automatu: zaklepe se, nafoukne a přepne nabídku (občas něco vyplivne zadarmo).
//   Zásoby v úrovních ekonomiky: ammo (náboje do signálky i nýtovačky), medkit, pills. Klávesa 5 = lékárnička, 6 = prášky.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarVending.generated.h"

class ALunarPlanet;
class ULunarEconomySubsystem;
class AMyProjectCharacter;

namespace LunarShop
{
	struct FItem { const TCHAR* Name; const TCHAR* Level; int32 Amount; double Price; };
	constexpr int32 Count = 6;                // 0 náboje, 1 lékárnička, 2 prášky, 3 káva (vypije se hned), 4 polaroid (+5 snímků), 5 film
	extern const FItem Items[Count];
	constexpr int32 StartAmmo = 12;          // první zásoba (i do starých uložených her)
	constexpr int32 MaxAmmo = 36;            // náboje jsou drahé a uneseš jich málo
	constexpr float MedkitHP = 50.f;
	/** Náboj na výstřel: false = došly (zpráva). */
	bool TakeAmmo(ULunarEconomySubsystem* Eco);
	int32 Ammo(ULunarEconomySubsystem* Eco);
	/** 0 lékárnička, 1 prášky (klávesy 5 a 6). */
	void UseItem(ULunarEconomySubsystem* Eco, AMyProjectCharacter* Me, int32 Which);
}

UCLASS()
class MYPROJECT_API ALunarVending : public AActor
{
	GENERATED_BODY()
public:
	ALunarVending();
	virtual void Tick(float Dt) override;
	static ALunarVending* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);
	bool Prompt(const FVector& P, FVector& At, FString& Label) const;
	bool Use(const FVector& P);
	/** Rána páčidlem. */
	void Whack();
	int32 Offer = 0;
private:
	UPROPERTY() class UStaticMeshComponent* Body = nullptr;
	UPROPERTY() class UPointLightComponent* Glow = nullptr;
	UPROPERTY() TArray<class USceneComponent*> Holo;     // hologram každé položky
	UPROPERTY() TArray<class UStaticMeshComponent*> Lit; // displej a cedule (blikají při ráně)
	float T = 0.f, Shake = 0.f, Pop = 0.f, Swap = 0.f;
	void Give(int32 I, bool bFree);
};
