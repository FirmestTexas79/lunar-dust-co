// Lunar Dust Co. - šest nástrojů na vysávání prachu. Každý jde 3x vylepšit: +25 % šířky záběru a x1,4 kontejner.
// Ceny a kapacity jsou rozložené na hru o 1-2 hodinách (model: Tools/economy_sim.py; nový nástroj zhruba každých 5-10 minut,
// vozidlo kolem 30. minuty, pak roboti, kteří s autem doklidí Měsíc). Kontejner = asi minuta vysávání, pak cesta k přijímači.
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
	constexpr double KrPerKg = 10.0; // výkupní cena prachu
	inline const FLunarToolDef Defs[Count] = {
		{ TEXT("Kartáček"),      TEXT("Ruční kartáček na drobnou práci. Úzký a pomalý, ale začíná každý."),          15.f,   8.f, 250.f,   5.0,     0,    70 },
		{ TEXT("Kartáč"),        TEXT("Širší hlava, větší zásobník. Zvládne i rohy a nerovnosti."),                  30.f,  10.f, 250.f,  12.0,   100,   120 },
		{ TEXT("Smetáček"),      TEXT("Středně široký smetáček s pevným vodičem prachu."),                           50.f,  12.f, 300.f,  25.0,   250,   300 },
		{ TEXT("Koště"),         TEXT("Klasické koště. Dobrý poměr šířky a velikosti kontejneru."),                  80.f,  14.f, 300.f,  45.0,   650,   650 },
		{ TEXT("Široké koště"),  TEXT("Skoro metr a půl široké koště na rovné plochy. Dělá široké cesty."),         140.f,  16.f, 350.f,  90.0,  3000,  1600 },
		{ TEXT("Vysavač"),       TEXT("Průmyslový vysavač. Největší záběr i zásobník, nejdražší vybavení."),        240.f,  20.f, 450.f, 160.0,  6000,  3000 },
	};
	inline double Capacity(int32 Tool, int32 Level) { return Defs[Tool].BaseKg * FMath::Pow(1.4, Level); }   // 1x, 1,4x, 2x, 2,7x
	inline float Width(int32 Tool, int32 Level) { return Defs[Tool].Width * (1.f + 0.25f * Level); }        // 1x ... 1,75x
	constexpr int32 CapMax = 8; // společný kontejner: každý nákup zvětší kontejnery všech nástrojů o 25 % (x1,25 složeně, nejvýš ~6x)
	inline int32 CapCost(int32 Level) { return FMath::RoundToInt(180.0 * FMath::Pow(2.5, Level)); } // 180, 450, 1125, 2813, ...
	inline int32 UpgradeCost(int32 Tool, int32 Level) { return Defs[Tool].UpBase << Level; } // Level = aktuální (0..2)
}

// Vozidla z garáže. Zatím jedno (malý zametač); další přibude jako další řádek v Defs.
struct FLunarVehicleDef
{
	const TCHAR* Name;
	const TCHAR* Desc;
	const TCHAR* Mesh;
	int32 Price;
	double BaseKg;     // zásobník bez vylepšení
	float Speed, Turn; // cm/s, stupně/s
	float Width;       // šířka sání v cm
};

namespace LunarVehicles
{
	constexpr int32 Count = 1, Ups = 3, MaxLevel = 5;
	inline const FLunarVehicleDef Defs[Count] = {
		{ TEXT("Zametač Z-1"), TEXT("Malý elektrický zametač s kartáči vpředu a zásobníkem vzadu. Uklízí celé oblasti a domů dojedeš rychle."), TEXT("/Game/Art/Meshes/SM_Sweeper.SM_Sweeper"), 1200, 100.0, 750.f, 80.f, 160.f },
	};
	inline const TCHAR* const UpName[Ups] = { TEXT("Zásobník"), TEXT("Motor a řízení"), TEXT("Sání") };
	inline const TCHAR* const UpDesc[Ups] = {
		TEXT("Větší zásobník na prach: každá úroveň ho zdvojnásobí."),
		TEXT("Silnější motor a ostřejší zatáčení: rychlejší jízda po Měsíci i návrat domů."),
		TEXT("Širší sací hubice: vozidlo bere širší pruh prachu."),
	};
	inline int32 UpCost(int32 Up, int32 Level) { static const int32 Base[Ups] = { 800, 1100, 1000 }; return Base[FMath::Clamp(Up, 0, Ups - 1)] << Level; }
	inline double Capacity(int32 L) { return Defs[0].BaseKg * FMath::Pow(2.0, L); }
	inline float Speed(int32 L) { return Defs[0].Speed + 130.f * L; }
	inline float Turn(int32 L) { return Defs[0].Turn + 15.f * L; }
	inline float Width(int32 L) { return Defs[0].Width + 50.f * L; }
}

