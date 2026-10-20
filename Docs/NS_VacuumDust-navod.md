# Niagara efekt NS_VacuumDust – postup

Kód je hotový: když vysáváš zónu s prachem, hra zapne Niagara systém na hubici vysavače a každý snímek mu předá dvě pozice. Efekt samotný vytvoříš v editoru (asi 15 minut). Dokud efekt není nastavený, funguje záložní verze s malými kuličkami.

## 1. Vytvoř systém

1. V Content Browseru vytvoř složku `Content/Art/Effects`.
2. Pravé tlačítko > **FX > Niagara System**.
3. Vyber „New system from selected emitter(s)“ a z šablon nejjednodušší sprite emitor (např. **Fountain** nebo **Simple Sprite Burst**). Pojmenuj `NS_VacuumDust`.
4. Otevři ho dvojklikem.

## 2. Přidej dva vstupy (User Parameters)

V panelu **Parameters** (vlevo) u skupiny **User Exposed** klikni na `+` a přidej:

| Název | Typ |
|---|---|
| `Source` | Position (nebo Vector3) |
| `Target` | Position (nebo Vector3) |

Názvy musí být přesně takhle, kód je plní jako `User.Source` (odkud zrnka vylétají, tedy z hromádky prachu) a `User.Target` (kam letí, tedy na hubici).

## 3. Nastav emitor

- **Emitter Properties**: vypni **Local Space** (částice se pohybují ve světě, ne s vysavačem).
- **Emitter Update > Spawn Rate**: `12` (decentní proud). Pokud je tam Spawn Burst, smaž ho.
- **Particle Spawn > Initialize Particle**: Lifetime `0.5`, Sprite Size `4 × 4`, Color `(0.9, 0.8, 0.55)` (barva prachu).
- **Particle Spawn > Add Sphere Location** (nebo jiný modul „Shape Location“): Sphere Radius `25`, Sphere Center nastav na `User.Source`. Vypni nebo smaž počáteční rychlost, ať zrnka nelétají do stran.
- **Particle Update > Add Point Attraction Force**: Attractor Position = `User.Target`, Attraction Strength zkus `4000`, Attraction Radius `400`. Pokud zrnka dolétají pomalu nebo kroužkují, zvyš sílu, nebo přidej do Update modul **Drag** (hodnota `2`), aby se uklidnila.
- **Particle Update > Scale Sprite Size**: zmenšuj velikost směrem k nule, ať zrnka na konci cesty zmizí.
- Ulož (`Ctrl+S`).

## 4. Zapoj do hry

1. **Edit > Project Settings > Game > Lunar Dust Co > Effects > Vacuum Effect** → vyber `NS_VacuumDust`.
2. Spusť hru a vysávej zónu s prachem. Zrnka mají letět z hromádek k hubici. Záložní kuličky se pak už nepoužijí.

## Když něco nejde

- **Nic se neukazuje:** zkontroluj, že se parametry jmenují přesně `Source` a `Target` a že je vypnutý Local Space.
- **Zrnka letí do špatného místa:** přepni Sphere Center a Attractor Position na správné parametry.
- **Je jich moc nebo málo:** změň Spawn Rate (12 je výchozí).
- **Chceš ten efekt vypnout:** v nastavení smaž Vacuum Effect, hra se vrátí k záložním kuličkám.
