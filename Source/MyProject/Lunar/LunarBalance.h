// THE LAST SWEEP - tabulka vyváženosti boje: všechna poškození a životy na jednom místě (odkazují se na ni zbraně, vozidlo,
// noční vlny, hnízda i stráže). Čím větší a důležitější nepřítel, tím víc života; stavby hnízd vydrží víc než pavouci.
// Rychlý přehled (den 1 / den 5):
//   skákač 17 / 17 (1 rána čímkoli)   pavouk 30 / 62   stráž hnízda 1,2-1,8x pavouka   královna 2600
//   páčidlo 45 (kombo 45/45/72, nabitý až 108), signálka 90, nýtovačka 17 (11 ran/s), vysavač-blaster 20, vozidlo 60-140 podle rychlosti
#pragma once
#include "CoreMinimal.h"

namespace LunarBalance
{
	// ---------- poškození hráče ----------
	constexpr float Crowbar = 45.f;   // páčidlo (na blízko, vodorovný švih)
	constexpr float Pistol = 90.f;    // Signálka: jedna rána, pak ruční nabití (1,7 s), omráčí
	constexpr float Rifle = 17.f;     // Nýtovačka NV-2 (automatická)
	constexpr float Blaster = 20.f;   // vysavač bez zbraně (PMB)
	/** Náraz vozidlem: od 250 cm/s výš, plná rychlost (750-1400 cm/s) = 60-140. */
	inline float Ram(float Speed) { return FMath::Max(0.f, Speed - 250.f) * 0.12f; }
	constexpr float RamMinSpeed = 350.f;

	// ---------- životy nepřátel ----------
	constexpr float Jumper = 17.f;                                                      // malý skákač: jedna rána
	inline float Spider(int32 Day) { return 30.f + 8.f * (Day - 1); }                   // noční pavouk
	inline float Guard(int32 Day, int32 Tier) { return Spider(Day) * (1.f + 0.2f * Tier); } // stráž hnízda (větší hnízdo = silnější)
	constexpr float Queen = 2600.f;                                                     // královna (trůn)

	// ---------- stavby hnízd (pořadí ENestPart: úl, líheň, snovací věž, kokon, oční totem, brána, pavučina, zem, trůn, kráter) ----------
	inline const float NestPart[10] = { 1400.f, 420.f, 800.f, 200.f, 500.f, 650.f, 160.f, -1.f, 7800.f, -1.f }; // -1 = nejde zničit
}
