# Lunar Dust Co.

3D inkrementální hra z první osoby pro PC o uklízení prachu na měsíčních základnách.
Semestrální projekt předmětu **Teorie počítačových her** (UHK). Tým: 3 lidé.

- **Engine:** Unreal Engine 5.8 (C++ pro logiku, Blueprinty jen na ladění hodnot a UI)
- **Platforma:** PC (Windows)
- **Styl:** stylizovaný low poly, modely z Blenderu, jedna sdílená paletová textura
- **Žánr:** inkrementální hra / idle management s 3D prvky
- **Termín:** kolem 7. 12. 2026 (přesné datum ověřit)

## O hře

Hráč řídí malou soukromou firmu, která uklízí prach na měsíčních základnách. Na začátku vysává prach ručně v malé oblasti kolem základny, za sesbíraný regolit dostává kredity a investuje je do lepšího vybavení: výkonnějších vysavačů, robotů a dronů, které postupně přebírají práci za něj.

Prach se v zónách neustále znovu usazuje, takže hráč vyvažuje ruční uklízení, automatizaci a investice do dalšího rozšiřování. Hru ozvláštňuje nízká gravitace a náhodné události (sluneční bouře, meteority, poruchy strojů). Postupně se odemykají nové zóny (moduly, krátery, další základny) a základnu je možné „přeložit" za trvalé bonusy.

Cíl: vybudovat z jednoho vysavače plně automatizované měsíční čisticí impérium.

## Harmonogram (7 týdnů)

Termíny jsou také jako **milníky** v záložce Issues → Milestones.

| Týden | Termín | Cíl |
|---|---|---|
| 1 | 19.–25. 10. | Příprava: repozitář, UE 5.8, prázdný projekt, build u všech; zadání odevzdáno; osnova dokumentace |
| 2 | 26. 10.–1. 11. | Vertikální řez: hráč vysává prach → kredity → HUD (placeholdery) |
| 3 | 2.–8. 11. | Upgrady a obchod, první automatizace (dron), modely vysavače a dronu |
| 4 | 9.–15. 11. | Zóny a usazování prachu, Niagara, první hotové modely ve hře |
| 5 | 16.–22. 11. | Události, ukládání hry (17. 11. je státní svátek) |
| 6 | 23.–29. 11. | Balancování, zvuk, UI, prestiž jen pokud vše ostatní stojí |
| 7 | 30. 11.–6. 12. | Zmrazení funkcí, opravy, finální build, dokončení dokumentace |

Pravidla: každý týden končí hratelnou verzí. Co se nestihne, vypadne (nejdřív prestiž, pak události). V týdnu 7 se nepřidávají nové funkce.

## Architektura (minimum)

| Třída | Role |
|---|---|
| `ULunarEconomySubsystem` | kredity, příjem za sekundu, nákup upgradů |
| `FLunarUpgradeDef` (řádek v `ULunarEconomySettings`, Project Settings) | cena, růst ceny, efekt, odemykací podmínka |
| `ADustZone` | množství prachu, usazování, odemčeno/zamčeno |
| `AVacuumCharacter` | pohyb v nízké gravitaci, ruční vysávání |
| `AAutomationUnit` | robot/dron uklízející zónu |
| `UEventDirector` | sluneční bouře, meteority, poruchy |
| `ULunarSaveGame` | uložení postupu |

Ekonomika: `cena = základ × růst^n` (růst 1,07–1,15), příjem = ruční výkon + Σ(automatizace × násobiče).

## Dokumentace

Píše se průběžně. Cíl: člověk, který projekt nikdy neuvidí, musí pochopit celou hru i její návrh.

1. Návrhový dokument (GDD)
2. Teoretická část (core loop, MDA, flow, zpětnovazební smyčky, schémata odměn, game feel)
3. Technická dokumentace (architektura, build, struktura složek, konvence)
4. Balancovací tabulka
5. Vývojový deník (týdenní zápis, kdo co dělal)
6. Návod pro hráče a screenshoty

## Pravidla práce v týmu

- Všichni na stejné verzi UE 5.8 (stejný hotfix).
- Git LFS pro assety. Jednu mapu upravuje vždy jen jeden člověk najednou.
- Práce přes issues a milníky; větev `main` musí jít vždy otevřít a sestavit.
- Pojmenování assetů: `SM_` (mesh), `T_` (textura), `M_` (materiál), `BP_` (blueprint), `NS_` (Niagara).
- Modely: FBX z Blenderu, pivot na zemi, jednotné měřítko, jedna paleta.
