// Lunar Dust Co. - šest nástrojů na vysávání prachu. Každý jde 3x vylepšit; každé vylepšení zvětší kontejner 5x.
#pragma once

#include "CoreMinimal.h"

struct FLunarToolDef
{
	const TCHAR* Name;
	const TCHAR* Desc;
	float Width, Depth, Reach; // otisk na zemi v cm a dosah v cm
	double BaseKg;             // kontejner bez vylepšení
	int32 Price;               // cena nákupu
	int32 UpBase;              // vylepšení: UpBase, 2x UpBase, 4x UpBase
};

namespace LunarTools
{
	constexpr int32 Count = 6, MaxLevel = 3;
	constexpr double KrPerKg = 5.0; // výkupní cena prachu
	inline const FLunarToolDef Defs[Count] = {
		{ TEXT("Kartáček"),      TEXT("Ruční kartáček na drobnou práci. Úzký a pomalý, ale začíná každý."),          10.f,   6.f, 250.f,  1.0,     0,    80 },
		{ TEXT("Kartáč"),        TEXT("Širší hlava, větší zásobník. Zvládne i rohy a nerovnosti."),                  20.f,  10.f, 250.f,  2.0,   300,   250 },
		{ TEXT("Smetáček"),      TEXT("Středně široký smetáček s pevným vodičem prachu."),                           32.f,  12.f, 300.f,  4.0,  1200,   900 },
		{ TEXT("Koště"),         TEXT("Klasické koště. Dobrý poměr šířky a velikosti kontejneru."),                  44.f,  14.f, 300.f,  6.0,  4000,  3000 },
		{ TEXT("Široké koště"),  TEXT("Metr široké koště na rovné plochy. Dělá široké cesty."),                      90.f,  16.f, 350.f, 10.0, 15000, 11000 },
		{ TEXT("Vysavač"),       TEXT("Průmyslový vysavač. Největší záběr i zásobník, nejdražší vybavení."),        150.f,  20.f, 450.f, 20.0, 60000, 40000 },
	};
	inline double Capacity(int32 Tool, int32 Level) { return Defs[Tool].BaseKg * FMath::Pow(5.0, Level); } // 1x, 5x, 25x, 125x
	constexpr int32 CapMax = 10; // celkový upgrade kapacity: každý nákup zvětší kontejnery všech nástrojů o 50 % (x1,5 složeně)
	inline int32 CapCost(int32 Level) { return FMath::RoundToInt(2000.0 * FMath::Pow(2.5, Level)); } // 2000, 5000, 12500, ...
	inline int32 UpgradeCost(int32 Tool, int32 Level) { return Defs[Tool].UpBase << Level; } // Level = aktuální (0..2)
}
