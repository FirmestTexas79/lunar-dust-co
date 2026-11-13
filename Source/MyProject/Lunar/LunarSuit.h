// THE LAST SWEEP - SKAFANDR: skříň v pravém šestiúhelníku základny (menu stanice 6). Figurína ve skříni ukazuje, co máš:
// láhve na zádech (1-3), akumulátor na boku, magnetické boty, tónované hledí, tlumicí polštáře, pancéřové pláty.
// Každé vylepšení má 3 úrovně (úrovně o2tank/battery sdílí se starším obchodem, ostatní s_*). Tools/make_power_suit_blender.py,
// ikony Tools/make_icons_power_suit.py.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarSuit.generated.h"

class UStaticMeshComponent;
class ALunarHUD;

struct FLunarSuitUp { const TCHAR* Level; const TCHAR* Name; const TCHAR* Desc; const TCHAR* Icon; int32 Cost[3]; };

namespace LunarSuit
{
	constexpr int32 Count = 6, MaxLevel = 3;
	inline const FLunarSuitUp Ups[Count] = {
		{ TEXT("o2tank"), TEXT("Kyslíková láhev"), TEXT("Další láhev na zádech. Venku vydržíš o polovinu déle za každou úroveň (6, 9, 12, 15 minut). Plnit ji ale musí zásoba kyslíku základny."), TEXT("suit_tank"), { 600, 1400, 3000 } },
		{ TEXT("battery"), TEXT("Akumulátor"), TEXT("Silnější článek pro svítilnu i magnet. Vydrží o 60 % déle za úroveň a svítilna dosvítí dál."), TEXT("suit_bat"), { 500, 1200, 2600 } },
		{ TEXT("s_boots"), TEXT("Magnetické boty"), TEXT("Těžké podrážky, které drží na prachu. Chůze o 8 % rychlejší za úroveň a sprint míň vyčerpá."), TEXT("suit_boots"), { 450, 1100, 2400 } },
		{ TEXT("s_visor"), TEXT("Antistatické hledí"), TEXT("Prach a mlha se na hledí drží o 30 % méně za úroveň. Širší kužel svítilny."), TEXT("suit_visor"), { 400, 1000, 2200 } },
		{ TEXT("s_damp"), TEXT("Tlumiče"), TEXT("Polštáře na kloubech a měkké podrážky. Pavouci a hnízda tě zaslechnou o 15 % blíž za úroveň."), TEXT("suit_damp"), { 700, 1600, 3400 } },
		{ TEXT("s_armor"), TEXT("Pancíř"), TEXT("Pláty na hrudi, ramenou a holeních. Kousnutí, rány a pavučiny o 12 % slabší za úroveň."), TEXT("suit_armor"), { 800, 1800, 3800 } },
	};
	int32 Level(const UWorld* W, int32 Up);
	/** Násobky pro hru (1 = bez vylepšení). */
	float WalkMul(const UWorld* W);
	float StaminaMul(const UWorld* W);
	float VisorMul(const UWorld* W);
	float HearMul(const UWorld* W);
	float HurtMul(const UWorld* W);
	float ConeMul(const UWorld* W);
}

UCLASS()
class MYPROJECT_API ALunarSuit : public AActor
{
	GENERATED_BODY()
public:
	ALunarSuit();
	virtual void Tick(float Dt) override;
	static ALunarSuit* Get(const UWorld* W);
	void Draw(ALunarHUD* H);
	bool Buy(int32 Up);
	void TestLayout();
private:
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	UPROPERTY() TArray<UStaticMeshComponent*> Tanks;
	UPROPERTY() UStaticMeshComponent* Battery = nullptr;
	UPROPERTY() UStaticMeshComponent* Boots = nullptr;
	UPROPERTY() UStaticMeshComponent* Visor = nullptr;
	UPROPERTY() UStaticMeshComponent* Damp = nullptr;
	UPROPERTY() UStaticMeshComponent* Armor = nullptr;
	FTransform Tf;
	bool bBuilt = false, bNear = false;
	int32 Shown[LunarSuit::Count] = { -1, -1, -1, -1, -1, -1 };
	void Build();
	void Refresh();
	UStaticMeshComponent* Part(const TCHAR* Mesh, const FVector& Loc, const FVector& Scale = FVector(1.f));
};
