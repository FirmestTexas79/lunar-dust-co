# Lunar Dust Co.

3D inkrementální hra z první osoby pro PC o těžbě a úklidu prachu na měsíční základně.
Semestrální projekt předmětu **Teorie počítačových her** (UHK).

- **Engine:** Unreal Engine 5.8.3 (logika v C++, Blueprinty na ladění hodnot a události)
- **Platforma:** PC (Windows)
- **Styl:** stylizovaný low poly, modely z Blenderu, jedna sdílená paleta
- **Žánr:** inkrementální úklidová hra (inspirace Moon Sweepers)
- **Termín:** kolem 7. 12. 2026

## O hře

Hráč uklízí prach na celém kulatém Měsíci (poloměr 150 m, 2000 zón). Začíná se zubním kartáčkem, prach se vysype
v základně na pólu a prodá. Za kredity se kupují lepší nástroje (u sebe jsou vždy dva), jejich vylepšení, pásy s tankery,
lis na cihly, prachové kontejnery daleko od základny, roboti, kteří kolem kontejnerů uklízejí sami, a vozidlo z garáže
(Zametač Z-1 se třemi vylepšeními). Dokončená zóna zeleně blikne a dá odměnu podle vzdálenosti od základny.
Když je uklizený celý Měsíc, hra končí.

## Ovládání

| Klávesa | Akce |
|---|---|
| WASD, myš, mezerník | pohyb, rozhlížení, skok |
| levé tlačítko | vysávání (rámeček na zemi ukazuje záběr), ve vozidle sání |
| R (držet) | natočení rámečku záběru |
| 1, 2, kolečko | nástroj ve slotu 1 / 2 (výměna ve stanici NÁSTROJE) |
| E | stanice, garáž, vysypat prach do kontejneru, nasednout a vystoupit z vozidla |
| Tab | menu Stavět (pás, lis, kontejner, robot) |
| X | tanker (5 kg) v náručí, LMB ho položí na pás |
| M | mapa (pohled shora, celý Měsíc) |
| ~ | konzole: `lunar.add`, `lunar.belttest`, `lunar.fleettest`, `lunar.zonetest`, `lunar.cleanall`, `lunar.pshot base/fleet/arrows` … |

## Sestavení

Potřebujeme Unreal Engine 5.8, Visual Studio 2022 (Game development with C++, .NET Framework 4.8 SDK), Git a Git LFS.
Projekt nedávat do složky OneDrive. Postup: `git lfs install`, `git clone`, dvojklik na `MyProject.uproject`.
Podrobně v technické dokumentaci.

## Struktura kódu (`Source/MyProject/Lunar/`)

| Třída | Role |
|---|---|
| `ULunarEconomySubsystem` | kredity, nástroje a sloty, vozidlo, ukládání, vznik světa |
| `ALunarPlanet` | kulatý Měsíc (krychle → koule), prach jako textura, zóny, odměny, uložení prachu |
| `ALunarStation` | budova základny, stanice Nástroje / Vylepšení / Přijímač prachu, garáž |
| `ALunarBelts` | pásy bez mřížky, zatáčky, lis, prachové kontejnery, tankery |
| `ALunarRobots` | uklízecí roboti u kontejnerů |
| `ALunarVehicle` | zaparkované vozidlo (řízení je v `AMyProjectCharacter`) |
| `ALunarHUD` | HUD a menu (ikony z `UI/Icons`, generuje `Tools/make_ui_icons.py`) |
| `ULunarSaveGame` | uložená hra (3 pozice) |
| `LunarTools.h` | tabulky nástrojů a vozidel (ceny, kapacity) |

Starší plochá aréna (voxelový terén, drony, noční vlny) zůstává v kódu, zapne se `lunar.flat 1`.

Modely a materiály se generují skripty v `Tools/` (Blender: `make_models_v3_blender.py`, `make_vehicles_blender.py`; Unreal:
`make_moon_material.py`, `import_models_v3.py`).

## Dokumentace

Návrhový dokument, teoretická analýza, technická dokumentace, testování a prezentace jsou publikované jako dokumenty
v claude.ai (zdroj pro odevzdání). Návod na Niagara efekt je v `Docs/NS_VacuumDust-navod.md`.

## Pravidla práce

- Git LFS pro assety, `main` musí jít vždy otevřít a sestavit, funkce se vyvíjejí ve větvích `feature/…`.
- Pojmenování assetů: `SM_`, `T_`, `M_`, `BP_`, `NS_`.
- Modely jsou náhradní, finální musí být vlastní práce autora.
