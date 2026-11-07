// THE LAST SWEEP - zbraně. Firma žádné nemá, všechno jsou přestavěné servisní nástroje (modely Tools/make_weapons_blender.py):
//   0 Páčidlo (na blízko, vždy u sebe, klávesa 3, LMB úder), 1 Signálka (pistole, leží na stole s hologramem v místnosti
//   s VYLEPŠENÍM), 2 Nýtovačka NV-2 (automatická, koupí se v inventáři). Střelná zbraň: klávesa 4 nebo PMB (vytáhne ji a střílí).
// Stav je v úrovních ekonomiky (ukládá se): wpn_own_1/2 = vlastní, wpn_gun = vybavená střelná zbraň (0 žádná, 1, 2).
// ALunarArmory drží pistoli na stole (dokud ji hráč nesebere) a kreslí výzvu [E].
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarArmory.generated.h"

class ALunarPlanet;
class ALunarHUD;
class ULunarEconomySubsystem;

namespace LunarWeapons
{
	struct FDef
	{
		const TCHAR* Name; const TCHAR* Mesh; const TCHAR* Icon;
		float Damage, Cooldown; bool bAuto; double Price;
		FVector Hold; FRotator HoldRot; FVector Muzzle;   // poloha v ruce (vůči kameře) a ústí hlavně (vůči modelu, cm)
		float Pitch;                                      // výška zvuku výstřelu
	};
	constexpr int32 Count = 3;
	extern const FDef Defs[Count];
	inline FName Owned(int32 I) { return FName(*FString::Printf(TEXT("wpn_own_%d"), I)); }
	inline const FName Gun(TEXT("wpn_gun"));
	bool Has(const ULunarEconomySubsystem* Eco, int32 I);
	int32 Equipped(const ULunarEconomySubsystem* Eco);    // 0 = žádná střelná zbraň
}

UCLASS()
class MYPROJECT_API ALunarArmory : public AActor
{
	GENERATED_BODY()
public:
	ALunarArmory();
	virtual void Tick(float Dt) override;
	static ALunarArmory* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);
	/** E u stolu s pistolí: sebere ji (a vybaví, když žádnou nemá). */
	bool UsePickup(class UPrimitiveComponent* Hit, const FVector& PlayerPos);
	/** Výzvy [E] nad pistolí, houbou v meteoritu, skříňkou/tlačítkem a zapředeným robotem. */
	void Draw(ALunarHUD* H);
	FVector PistolSpot() const;
private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	UPROPERTY() class UStaticMeshComponent* Pistol = nullptr;
	UPROPERTY() class UPointLightComponent* Glint = nullptr;
	float T = 0.f;
	bool bPlaced = false;
	void PlaceOnTable();
	void DrawKey(ALunarHUD* H, const FVector& At, const FString& Label, float Far) const;
};
