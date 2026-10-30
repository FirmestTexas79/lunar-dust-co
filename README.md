# Lunar Dust Co.

3D inkrementální hra z první osoby pro PC o těžbě a úklidu prachu na měsíční základně.
Semestrální projekt předmětu **Teorie počítačových her** (UHK).

- **Engine:** Unreal Engine 5.8.3 (logika v C++, Blueprinty na ladění hodnot a události)
- **Platforma:** PC (Windows)
- **Styl:** stylizovaný low poly, modely z Blenderu, jedna sdílená paleta
- **Žánr:** inkrementální hra s nočními vlnami nepřátel a kopáním do voxelové půdy
- **Termín:** kolem 7. 12. 2026

## O hře

Přes den hráč vysává prach a vrtá do země, prodává ho v depu a kupuje vylepšení ve stromu (vysavač, drony, roboti, věže, vrták).
V noci přijdou vlny nepřátel, které brání základnu. Na mapě 300 × 200 × 50 m jsou tři lokace (základna, okolí, kráter).
Kopat se dá v zónách 5 × 5 m a pod povrchem. NPC zadávají úkoly (questy).

## Ovládání

| Klávesa | Akce |
|---|---|
| WASD, myš, mezerník | pohyb, rozhlížení, skok |
| levé tlačítko | vysávání prachu |
| pravé tlačítko | střelba |
| F | prodej prachu v depu |
| Q | vrtání (po koupi Ruční vrtačky) |
| E | mluvit s NPC / odemknout zónu |
| Tab | obchod se stromem vylepšení |
| ~ | konzole: `lunar.add`, `lunar.buy`, `lunar.tier`, `lunar.night`, `lunar.day`, `lunar.event`, `lunar.digtest` … |

## Sestavení

Potřebujeme Unreal Engine 5.8, Visual Studio 2022 (Game development with C++, .NET Framework 4.8 SDK), Git a Git LFS.
Projekt nedávat do složky OneDrive. Postup: `git lfs install`, `git clone`, dvojklik na `MyProject.uproject`.
Podrobně v technické dokumentaci.

## Struktura kódu (`Source/MyProject/Lunar/`)

| Třída | Role |
|---|---|
| `ULunarEconomySubsystem` | kredity, úrovně, příjem, svět a jeho vznik |
| `ULunarEconomySettings`, `FLunarUpgradeDef` | tabulka vyvážení a strom vylepšení |
| `ALunarTerrain` | voxelová půda (2,5 cm), vrtání, sedimentace po buňkách 25 cm |
| `ADustZone`, `ADustDepot`, `AAutomationUnit` | zóny s prachem, depo, drony a roboti |
| `ADayNightDirector`, `AEnemyUnit`, `ATurret` | den a noc, vlny, obrana |
| `AQuestGiver` | NPC s úkoly |
| `AEventDirector` | náhodné události |
| `ALunarHUD` | HUD a obchod |
| `ULunarSaveGame` | ukládání a offline příjem |

## Dokumentace

Návrhový dokument, teoretická analýza, technická dokumentace, testování a prezentace jsou publikované jako dokumenty
v claude.ai (zdroj pro odevzdání). Návod na Niagara efekt je v `Docs/NS_VacuumDust-navod.md`.

## Pravidla práce

- Git LFS pro assety, `main` musí jít vždy otevřít a sestavit, funkce se vyvíjejí ve větvích `feature/…`.
- Pojmenování assetů: `SM_`, `T_`, `M_`, `BP_`, `NS_`.
- Modely jsou náhradní, finální musí být vlastní práce autora.
