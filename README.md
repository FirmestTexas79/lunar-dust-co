<div align="center">

<img src="Docs/img/header.jpg" alt="THE LAST SWEEP" width="100%">

# THE LAST SWEEP

**Vysávej celý Měsíc. Postav továrnu na prach. A pak si vyslechni, co s tím má v plánu ten pán v kabrioletu.**

![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.8-0e1128?logo=unrealengine&logoColor=white)
![Platforma](https://img.shields.io/badge/platforma-PC%20(Windows)-1f6feb)
![Žánr](https://img.shields.io/badge/%C5%BE%C3%A1nr-inkrementální%20%C3%BAklid-ff7a14)
![Pohled](https://img.shields.io/badge/pohled-z%20první%20osoby-555)
![Stav](https://img.shields.io/badge/stav-hotovo-2ea043)

*pracovní název v kódu: Lunar Dust Co.*

### [🌐 Web hry, trailer a stažení](https://the-last-sweep.vercel.app/)

</div>

---

## O hře

Jsi jediný zaměstnanec měsíční úklidové firmy a před sebou máš **celý Měsíc**: kouli o poloměru 150 metrů a 2000 zón, které
jsou pořád pokryté prachem. Začínáš se zubním kartáčkem. Prach vysypeš v základně na pólu, prodáš ho a za kredity si kupuješ
lepší nástroje, pásy s tankery, lis na cihly, prachové kontejnery, uklízecí roboty a vozidlo z garáže.

Co začne jako klidné čištění, se časem změní na továrnu. A když je uklizeno všechno, někdo se ozve.

<table>
<tr>
<td width="50%"><img src="Docs/img/shot_base.jpg" alt="Hala základny"></td>
<td width="50%"><img src="Docs/img/shot_zones.jpg" alt="Měsíc a zóny prachu"></td>
</tr>
<tr>
<td align="center"><sub>Hala základny: kužel světla z kopule, skříně a stanice</sub></td>
<td align="center"><sub>Celý Měsíc: 1 984 zón prachu a jeden zametač</sub></td>
</tr>
</table>

## Jak hrát

1. Stáhni `TheLastSweep.zip` (474 MB) z [vydání 1.0](https://github.com/FirmestTexas79/lunar-dust-co/releases/tag/v1.0) nebo z webu [the-last-sweep.vercel.app](https://the-last-sweep.vercel.app/).
2. Rozbal a spusť `TheLastSweep/TheLastSweep.exe`. Unreal ani Visual Studio nejsou potřeba.
3. Windows SmartScreen může varovat, protože hra není podepsaná: **Další informace → Přesto spustit**.

Požadavky: Windows 10/11 64 bit, grafika s DirectX 12.

## Hlavní rysy

- **Kulatý Měsíc, ne plochá mapa.** Chodíš po povrchu koule, gravitace míří vždy do středu a zóny mění barvu podle toho, jak moc jsou čisté.
- **Inkrementální smyčka.** Vysaj, prodej, vylepši. Dva nástroje u sebe, od kartáčku po vysavač, každý se třemi vylepšeními.
- **Pavoučí hnízda jako ve Factoriu.** Po Měsíci stojí základny frakce Snovačů: čím dál od nás, tím větší (Zámotek, Doupě, Hnízdiště, Královnin trůn na odvrácené straně). Úl, líhně, snovací věže, oční totemy, kokony a zapředené krátery. Pod pavučinou nejde vysávat, takže kdo chce uklidit celý Měsíc, musí hnízda vyčistit. Za úsvitu se rozrůstají. Na odvrácené straně čeká obří královna a z hnízd lezou skákači, kteří ti skočí na hledí a vysávají prach i kredity (2 % za sekundu, každou sekundou víc).
- **The Bellwether.** Od třetí noci se na obzoru objeví vysoká postava bez obličeje. Když se nedíváš, je blíž. Tma houstne, světla blikají, vysílačka přehrává tvé vlastní zvuky a zvon zní odevšad. Potřetí už neodejde s prázdnou.
- **Automatizace.** Pásy bez mřížky se zatáčkami, tankery, lis na cihly, kontejnery daleko od základny a roboti, kteří kolem nich uklízejí sami.
- **Dvě vozidla v garáži:** Zametač Z-1 a těžký pásový sběrač TS-9 „Krtek“ (9000 kr, 3 m válec, kabina se světlomety, majáky, 4× větší zásobník, silnější náraz). Vylepšení platí pro obě, v garáži se mezi nimi přepíná.
- **Úvod nové hry:** dopis z personálního oddělení (začerněné slovo), přílet nad základnu se vzkazy řídícího střediska, probuzení v hale a pět kroků nápovědy. Mezerník (podržet) přeskočí film.
- **Životy, výdrž, mysl:** 4 dílky života nad lištou. Prach v nádrži je štít: kousnutí bere prach, bez prachu jde do života, ale postupně. Pavučinová koule královny dílek zalepí a ten pomalu krvácí. Výdrž pro sprint, skok a páčidlo. Mysl (3 kosočtverce) ubírají dotyky Bellwethera. Na nule životů se hráč probudí v hale bez prachu a s −20 % kreditů.
- **Noc:** venku mimo světla je tma. Pavouci tě zahlédnou zblízka, s baterkou, na osvětlené plošině nebo při sprintu zdálky, pak loví a koušou. Vchod do základny má posuvné dveře (E): zavřené = jsi v bezpečí, pavouk chvíli škrábe a odejde. Otevřenými dveřmi vleze dovnitř.
- **Úkryty:** 12 míst (nouzové skříně se štěrbinami v hale a u plošiny, převrácené kontejnery, vraky vozítek na pláni). E = zalézt / vylézt. Schovaného hráče pavouk nevidí; kdo tě viděl zalézt, úkryt rozerve a vytáhne tě. Zblízka slyší dech: mezerník ho zadrží (bere výdrž), když dojde, zalapáš po dechu. Modely `Tools/make_hideouts_blender.py`, test `lunar.hidetest`.
- **Útržky spisů:** pět papírů od předchozí posádky (u vitríny, u nouzové páky, před skříňkou za VYLEPŠENÍM, v garáži, u skříně na plošině). Každý nenápadně navede k něčemu skrytému a zapíše se do deníku. Test `lunar.notetest`.
- **Ranní hovory správy stanice:** každé ráno zavolá Tomáš (vysílačka, titulky) a dá úkol, který se objeví v deníku. Postupně se prořekne, že je mrtvý správce předchozí posádky (ten z kazet). Rádio v hale (E) přehraje všechny hovory podle dne i nalezené kazety. Test `lunar.radiotest`.
- **Automat v hale:** před automatem se točí hologram nabídky (náboje, lékárnička, prášky na hlavu), E koupí, švih páčidlem automat otřese a přepne nabídku (občas něco vyplivne). Střelné zbraně berou náboje; 5 = lékárnička, 6 = prášky.
- **Kyslík:** láhev vlevo od životů; venku vydrží asi 6 minut, v základně se plní jen se zavřenými oběma vchody, na nule se dusíš.
- **Baterka:** svítí asi 90 s, dobíjí se jen v základně, pod 15 % bliká.
- **Základna jako opuštěná stanice:** zevnitř Alien Isolation / Dead Space (tmavé obložení, sloupy, trubky, nosníky, lampy v kleci, blikající zářivka, rudá nouzová světla, skutečná okna s výhledem ven), zvenku technopunk z geometry nodes (stovky serepetiček, svazky prověšených kabelů, kůly, nádrže a stožáry na střeše), neonové cedule s brumem, šmouhy, závěje a harampádí.
- **Konec SPRÁVCE:** po Tomášově přiznání jde na rádiu převzít směnu; Tomáš během hry reaguje na to, co děláš (kapsle, tlačítko, prášky, výpadek).
- **Noci v základně:** občas výpadek proudu (rudá nouzová světla, páka v dílně), za okny občas přeběhne silueta.
- **Kapsle 7:** schody v dílně vedou do patra a chodbičkou do obytné kapsle venku s panoramatickým oknem a bednou výbavy.
- **Deník (J):** úkoly vlevo, zápisy hlavního hrdiny vpravo; přibývají podle toho, co se ve hře stane.
- **Lenčin příběh:** po odemčení sklepa s ní jde mluvit (E). Pošle hráče pro tři kazety (garáž, hala u výtahu, venku u modrého světla). Po všech třech dořekne, co se stalo se směnou, a klec zůstane prázdná (achievement Poslední píseň).
- **Skrytý konec MYCELIUM / ROZPUŠTĚN:** v noci s aspoň 5 houbami ve vitríně vitrína šeptá a jde je [E] ochutnat. Následuje nekonečná chodba, která se postupně rozpadá (houby, dýchající zdi, rudá světla, Bellwether vpředu).
- **Odměny za zóny.** Dokončená zóna zeleně zabliká a vyplatí podle vzdálenosti od základny.
- **Konec hry** ve stylu PS1 hororů s VHS obrazem, hlasem a jednou nabídkou, kterou nejde jen tak odmítnout.
- **Tajemství pod základnou.** Pozorný hráč najde cestu, kterou návrh hry nezmiňuje.

<table>
<tr>
<td width="50%"><img src="Docs/img/shot_vehicle.jpg" alt="Pásový sběrač Krtek"></td>
<td width="50%"><img src="Docs/img/shot_night.jpg" alt="Pavouk v noci"></td>
</tr>
<tr>
<td align="center"><sub>Těžký pásový sběrač TS-9 „Krtek“</sub></td>
<td align="center"><sub>Noc: pavouci loví</sub></td>
</tr>
<tr>
<td width="50%"><img src="Docs/img/shot_nest.jpg" alt="Pavoučí hnízdo"></td>
<td width="50%"><img src="Docs/img/shot_silos.jpg" alt="Prachové kontejnery"></td>
</tr>
<tr>
<td align="center"><sub>Pavoučí hnízdo Snovačů</sub></td>
<td align="center"><sub>Řada prachových kontejnerů</sub></td>
</tr>
<tr>
<td colspan="2"><img src="Docs/img/shot_capsule.jpg" alt="Kapsle 7 a Země"></td>
</tr>
<tr>
<td colspan="2" align="center"><sub>Kapsle 7 a Země nad obzorem</sub></td>
</tr>
</table>

## Informace

| | |
|---|---|
| **Tým** | Samuel Matasovský (Head Director: návrh, programování, modely, zvuk, trailer, web), Dominik Petráš (testování a zpětná vazba), Tomáš Etrich (ověření buildu a živá ukázka) |
| **Předmět** | Teorie počítačových her, Univerzita Hradec Králové |
| **Engine** | Unreal Engine 5.8.3, logika v C++ |
| **Platforma** | PC, Windows 10 / 11 (64 bit) |
| **Žánr** | inkrementální úklidová hra z první osoby |
| **Styl** | stylizovaný low poly, jedna sdílená paleta, modely z Blenderu |
| **Jazyk** | čeština |
| **Obhajoba** | 7. 12. 2026 |
| **Web** | [the-last-sweep.vercel.app](https://the-last-sweep.vercel.app/) |

## Hlavní hrdina

<img src="Docs/img/astronaut.jpg" alt="Astronaut" align="right" width="200">

Hranatý bílý skafandr, přilba s oranžovým rámem a tmavým průhledem, šedý panel na hrudi a anténa na zádech.
Z první osoby ho vidíš jen jako stín a ruce, třetí osobu zapneš klávesou **V**.

<br clear="right">

---

## Ovládání

| Klávesa | Akce |
|---|---|
| WASD, myš, mezerník | pohyb, rozhlížení, skok |
| levé tlačítko | vysávání (rámeček na zemi ukazuje záběr), ve vozidle sání |
| R (držet) | natočení rámečku záběru (když na hledí nesedí skákač) |
| 1, 2 | úklidový nástroj ve slotu 1 / 2 (výměna ve stanici NÁSTROJE) |
| kolečko myši | projde celou lištu: slot 1, slot 2, páčidlo, střelná zbraň (prázdné sloty přeskočí) |
| 3 | páčidlo (zbraň na blízko, vždy u sebe), LMB vodorovný švih |
| 4 nebo pravé tlačítko | vytáhne vybavenou střelnou zbraň (Signálka leží na stole s hologramem, Nýtovačka se kupuje v inventáři), LMB/PMB střílí |
| I | inventář: Úklid (sloty, suroviny) a Souboj (páčidlo, vybavení a koupě střelné zbraně) |
| E | stanice, garáž, vysypat prach do kontejneru, skladu munice nebo Prachometu, nasednout a vystoupit z vozidla, sebrat houbu z meteoritu, strhnout pavučinu ze zapředeného robota, otevřít skříňku; nad věcí, se kterou jde něco udělat, se zblízka vznáší klávesa E |
| Tab | menu Stavět (pás, lis, kontejner, robot, Prachomet, Těžká věž, Reflektor, sklad munice) |
| U | u věže: vylepšení za chitin |
| R (mačkat) | skákači na hledí: plní ukazatel, plný = rukou je smeteš (čím víc skákačů, tím pomaleji); omráčeného zastřel, vrátí vysáté |
| E u páky (místnost s VYLEPŠENÍM) | nouzové napájení: pásy, lis a roboti stojí, světla základny rudnou |
| jízda vozidlem | vozidlo se naklání podle terénu; náraz do pavouků a staveb hnízd jim dá poškození podle rychlosti |
| X | tanker (1 kg) v náručí, LMB ho položí na pás |
| pravé tlačítko | bez zbraně střílí vysavač (blaster); podržením na robotu ho vezmeš do inventáře |
| J | deník (journal): úkoly a zápisy |
| K | seznam achievementů |
| L | baterka na přilbě (asi 90 s, dobíjí se v základně; pavouci tě s ní vidí zdálky) |
| 5 / 6 | lékárnička (+50 životů, strhne pavučinu) / prášky na hlavu (vrátí jeden dílek mysli); kupují se v automatu v hale |
| E u automatu / švih páčidlem | koupit, co se před automatem vznáší (náboje, lékárnička, prášky) / automat se otřese a přepne nabídku (občas něco vyplivne) |
| Shift | sprint (stojí výdrž) |
| V | první / třetí osoba |
| Esc (v editoru P) | pauza: pokračovat, uložit, načíst, nastavení, hlavní menu, vypnout |
| M | mapa (pohled shora, celý Měsíc) |
| ~ | konzole (jen vývojová verze): `lunar.add`, `lunar.cleanall`, `lunar.event stars/meteors/storm`, `lunar.skytest`, `lunar.twilight`, `lunar.night`, `lunar.towertest`, `lunar.nest list/goto 3/clear/grow`, `lunar.nesttest`, `lunar.broodtest`, `lunar.bell start/hunt/catch/ending/leave` (catch = jen chycení bez trestu), `lunar.belltest` (jen automatický test, přesouvá hráče), `lunar.weapontest`, `lunar.queentest`, `lunar.introtest`, `lunar.intro`, `lunar.loretest`, `lunar.devourtest`, `lunar.bell devour`, `lunar.vehtest`, `lunar.myceltest`, `lunar.atmotest`, `lunar.ambtest`, `lunar.ach 0..4`, `lunar.belttest`, `lunar.pshot hall` … |

## Pro vývojáře

### Sestavení

Potřebujeme Unreal Engine 5.8, Visual Studio 2022 (Game development with C++, .NET Framework 4.8 SDK), Git a Git LFS.
Projekt nedávat do složky OneDrive. Postup: `git lfs install`, `git clone`, dvojklik na `MyProject.uproject`.
Podrobně v technické dokumentaci.

### Zabalení hry pro jiné PC

Zavři editor a dvojklikni na `Tools/zabalit.bat`. Vznikne `Build/TheLastSweep.zip` (asi 540 MB, přibalí i `UI/Icons`, `UI/Fonts` a `UI/Tym.txt`): stačí ho poslat, na druhém PC
rozbalit a spustit `TheLastSweep/MyProject.exe`. Unreal ani Visual Studio tam není potřeba.

### Blueprinty

Grafy `BP_EventDirector` (události na obloze), `BP_Tower` (efekty výstřelu věží) `BP_DayNight` (siréna, majáky, ranní hlášení) a `BP_Nest` (efekty a zvuky hnízd) a UMG widget `WBP_AchievementToast` (/Game/UI: okno odemčeného achievementu, rozložení i graf) staví commandlet `LunarBuildBP` z kódu, pak jde upravovat v editoru:
`UnrealEditor-Cmd.exe MyProject.uproject -run=LunarBuildBP` (jen jedna část: `-only=events`, `-only=night`, `-only=nest` nebo `-only=ui`; editor zavřený, původní soubor se zálohuje do `Saved/BPBackup`).

## Struktura kódu (`Source/MyProject/Lunar/`)

| Třída | Role |
|---|---|
| `ULunarEconomySubsystem` | kredity, nástroje a sloty, vozidlo, ukládání, vznik světa |
| `ALunarPlanet` | kulatý Měsíc (krychle → koule), prach jako textura, zóny, odměny, uložení prachu |
| `ALunarStation` | budova základny, stanice Nástroje / Vylepšení / Přijímač prachu, garáž |
| `ALunarBelts` | pásy bez mřížky, zatáčky, lis, prachové kontejnery, tankery |
| `ALunarRobots` | uklízecí roboti u kontejnerů |
| `ALunarVehicle` | zaparkované vozidlo (řízení je v `AMyProjectCharacter`) |
| `ALunarHUD` | HUD, hlavní menu s CRT úvodem, pauza, nastavení, achievementy (ikony z `UI/Icons`) |
| `LunarSettings` | nastavení hry (rozlišení, FOV, citlivost, hlasitosti, retro filtr) |
| `ADayNightDirector`, `AEnemyUnit` | den, soumrak a noc, ranní hlášení; pavouci (`ESpiderKind`: obyčejný, královna, skákač) s výběrem cíle, cestou A*, žraním prachu a pavučinou na roboty; skákač skáče na hledí a vysává (BP potomek `BP_DayNight`) |
| `ALunarArmory`, `LunarWeapons` | zbraně (páčidlo, Signálka, Nýtovačka), pistole na stole s hologramem, výzvy [E] nad věcmi; přepínání a střelba jsou v `AMyProjectCharacter` |
| `ALunarAmbience` | atmosféra: zářivky a hučení základny, dech ve skafandru, kroky, ozvěny z prázdných místností, blikání světel, barvy obrazu; PS1 chvění vrcholů v režimu PSX (`MPC_Lunar`, `Tools/add_psx_jitter.py`) |
| `ALunarIntro` | úvod nové hry a nápověda prvních kroků |
| `ALunarDiary` | deník (L): úkoly a zápisy |
| `ALunarMycelium` | skrytý konec č. 03: vitrína v noci, nekonečná chodba nad pólem (posun o 4 moduly), spis ROZPUŠTĚN |
| `ALunarBellwether` | entita č. 02: pozorovatel, rušení, lov, tři dotyky a skrytý konec; nouzová páka v hale, houstnoucí tma (post-process) |
| `ALunarNest` | pavoučí hnízda: rozmístění podle vzdálenosti, stavby se životy, stráže a královna, pavučina pod kterou nejde vysávat, růst za úsvitu (BP potomek `BP_Nest`) |
| `ALunarTower`, `ALunarPickup` | věže noční obrany a sklad munice (BP potomek `BP_Tower`), chitin a pytel prachu z pavouka |
| `AEventDirector`, `ALunarSkyFx` | události: bouře, hvězdný déšť, meteority (BP potomek `BP_EventDirector`) |
| `ALunarFinale`, `ALunarBasement` | konec hry s BATSIGNALEM, tajný sklep (vstup: duhové tlačítko „lolxd“ ve skříňce za VYLEPŠENÍM) |
| `ULunarSaveGame` | uložená hra (3 pozice) |
| `LunarTools.h` | tabulky nástrojů a vozidel (ceny, kapacity) |
| `LunarBalance.h` | tabulka boje: poškození zbraní a vozidla, životy skákačů, pavouků, stráží, královny a staveb hnízd |

Starší plochá aréna (voxelový terén, drony, noční vlny) zůstává v kódu, zapne se `lunar.flat 1`.

Modely a materiály se generují skripty v `Tools/` (Blender: `make_models_v3_blender.py`, `make_vehicles_blender.py`, `make_towers_blender.py`, `make_nest_blender.py`, `make_brood_blender.py`, `make_bellwether_blender.py`, `make_weapons_blender.py` + sdílené `blender_lib.py`; Unreal:
`make_moon_material.py`, `import_models_v3.py`, `import_nest.py`, `import_brood.py`, `import_bellwether.py`, `import_weapons.py`). Zvuky Bellwethera syntetizuje `make_bell_audio.py` (numpy).

Přestavba základny (12. 11.): `make_base_blender.py` + `import_base.py` (automat, obklady, sloupy, rámy oken, lampy, trubky),
`make_greebles_blender.py` + `import_greebles.py` (nádrže, klimatizace, stožáry, cedule) a `make_base_greebles_gn.py`
(Blender 5, geometry nodes: Distribute Points on Faces + Instance on Points na zjednodušené zdi a střechy, řetězovky kabelů
přes Curve to Mesh, vše jako jeden model `SM_BaseGreebles`). FBX jdou přes Git LFS. Nové třídy: `ALunarVending` (automat, test
`lunar.vendtest shot`), `ALunarRadio` (hovory správy stanice, `lunar.radiotest`); `ALunarStation` staví interiér, opotřebení a kapsli
(`BuildInterior`, `BuildWeathering`, `BuildPod`).

## Dokumentace

Kompletní dokumentace projektu (návrh, čas, mechaniky, ovládání, výsledky testování, známé chyby) je odevzdaná jako PDF
v systému Oliva. Web hry je ve větvi `web` a nasazený na [the-last-sweep.vercel.app](https://the-last-sweep.vercel.app/).
Návod na Niagara efekt je v `Docs/NS_VacuumDust-navod.md`.

## Pravidla práce

- Git LFS pro assety, `main` musí jít vždy otevřít a sestavit, funkce se vyvíjejí ve větvích `feature/…`.
- Pojmenování assetů: `SM_`, `T_`, `M_`, `BP_`, `NS_`.
