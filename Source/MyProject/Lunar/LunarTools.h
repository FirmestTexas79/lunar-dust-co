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
	constexpr int32 Count = 7, MaxLevel = 3, Magnet = 6; // 6 = MAGNET: bere jen železný prach, jede ze společné baterie se svítilnou
	constexpr double KrPerKg = 10.0; // výkupní cena prachu
	inline const FLunarToolDef Defs[Count] = {
		{ TEXT("Kartáček"),      TEXT("Ruční kartáček na drobnou práci. Úzký a pomalý, ale začíná každý."),          15.f,   8.f, 250.f,   5.0,     0,    70 },
		{ TEXT("Kartáč"),        TEXT("Širší hlava, větší zásobník. Zvládne i rohy a nerovnosti."),                  30.f,  10.f, 250.f,  12.0,   100,   120 },
		{ TEXT("Smetáček"),      TEXT("Středně široký smetáček s pevným vodičem prachu."),                           50.f,  12.f, 300.f,  25.0,   250,   300 },
		{ TEXT("Koště"),         TEXT("Klasické koště. Dobrý poměr šířky a velikosti kontejneru."),                  80.f,  14.f, 300.f,  45.0,   650,   650 },
		{ TEXT("Široké koště"),  TEXT("Skoro metr a půl široké koště na rovné plochy. Dělá široké cesty."),         140.f,  16.f, 350.f,  90.0,  3000,  1600 },
		{ TEXT("Vysavač"),       TEXT("Průmyslový vysavač. Největší záběr i zásobník, nejdražší vybavení."),        240.f,  20.f, 450.f, 160.0,  6000,  3000 },
		{ TEXT("Magnet"),        TEXT("Elektromagnet na železný prach (rezavé žíly), který jiné nástroje neseberou. V ruce je zároveň detektor kovu: pípá u zakopaných věcí. Bere baterii svítilny."), 200.f,  200.f, 400.f,  20.0,  1500,   800 },
	};
	inline double Capacity(int32 Tool, int32 Level) { return Defs[Tool].BaseKg * FMath::Pow(1.4, Level); }   // 1x, 1,4x, 2x, 2,7x
	inline float Width(int32 Tool, int32 Level) { return Defs[Tool].Width * (1.f + 0.25f * Level); }        // 1x ... 1,75x
	constexpr int32 CapMax = 8; // společný kontejner: každý nákup zvětší kontejnery všech nástrojů o 25 % (x1,25 složeně, nejvýš ~6x)
	inline int32 CapCost(int32 Level) { return FMath::RoundToInt(180.0 * FMath::Pow(2.5, Level)); } // 180, 450, 1125, 2813, ...
	inline int32 UpgradeCost(int32 Tool, int32 Level) { return Defs[Tool].UpBase << Level; } // Level = aktuální (0..2)
}

// Vozidla z garáže: 0 malý zametač Z-1, 1 těžký pásový sběrač TS-9 „Krtek“ (Tools/make_harvester_blender.py). Venku je vždy jen jedno
// (to druhé čeká v garáži, v menu GARÁŽ se dá vyměnit). Vylepšení (zásobník, motor, sání) platí pro obě.
struct FLunarVehicleDef
{
	const TCHAR* Name;
	const TCHAR* Desc;
	const TCHAR* Mesh;
	int32 Price;
	double BaseKg;              // zásobník bez vylepšení
	float Speed, Turn;          // cm/s, stupně/s
	float Width;                // šířka sání v cm
	float WidthUp, SpeedUp;     // za úroveň vylepšení sání / motoru
	float CapR, CapHalf;        // kolize při jízdě (kapsle), CapHalf = výška středu nad zemí
	float CamBack, CamUp;       // kamera za vozidlem
	float FrontX;               // sání: kus před středem vozidla
	float RamMul;               // náraz: násobek poškození
	const TCHAR* Drum;          // rotační válec vpředu (nebo nullptr)
	const TCHAR* Icon;
};

namespace LunarVehicles
{
	constexpr int32 Count = 2, Ups = 3, MaxLevel = 5;
	inline const FLunarVehicleDef Defs[Count] = {
		{ TEXT("Zametač Z-1"), TEXT("Malý elektrický zametač s kartáči vpředu a zásobníkem vzadu. Uklízí celé oblasti a domů dojedeš rychle."),
			TEXT("/Game/Art/Meshes/SM_Sweeper.SM_Sweeper"), 1200, 100.0, 750.f, 80.f, 160.f, 50.f, 130.f, 70.f, 88.f, 480.f, 250.f, 95.f, 1.f, nullptr, TEXT("veh_sweeper") },
		{ TEXT("Sběrač TS-9 „Krtek“"), TEXT("Těžký pásový sběrač s kabinou, třímetrovým válcem a obřím zásobníkem. Pomalejší, ale bere celé pruhy Měsíce, svítí do tmy a pavouky i stavby hnízd převálcuje."),
			TEXT("/Game/Art/Meshes/SM_Harvester.SM_Harvester"), 9000, 400.0, 620.f, 55.f, 320.f, 70.f, 100.f, 140.f, 140.f, 900.f, 430.f, 300.f, 1.8f, TEXT("/Game/Art/Meshes/SM_Harvester_Drum.SM_Harvester_Drum"), TEXT("veh_harvester") },
	};
	inline const TCHAR* const UpName[Ups] = { TEXT("Zásobník"), TEXT("Motor a řízení"), TEXT("Sání") };
	inline const TCHAR* const UpDesc[Ups] = {
		TEXT("Větší zásobník na prach: každá úroveň ho zdvojnásobí. Platí pro obě vozidla."),
		TEXT("Silnější motor a ostřejší zatáčení: rychlejší jízda po Měsíci i návrat domů. Platí pro obě vozidla."),
		TEXT("Širší sací hubice: vozidlo bere širší pruh prachu. Platí pro obě vozidla."),
	};
	inline int32 UpCost(int32 Up, int32 Level) { static const int32 Base[Ups] = { 800, 1100, 1000 }; return Base[FMath::Clamp(Up, 0, Ups - 1)] << Level; }
	inline double Capacity(int32 T, int32 L) { return Defs[T].BaseKg * FMath::Pow(2.0, L); }
	inline float Speed(int32 T, int32 L) { return Defs[T].Speed + Defs[T].SpeedUp * L; }
	inline float Turn(int32 T, int32 L) { return Defs[T].Turn + 15.f * L; }
	inline float Width(int32 T, int32 L) { return Defs[T].Width + Defs[T].WidthUp * L; }
}

