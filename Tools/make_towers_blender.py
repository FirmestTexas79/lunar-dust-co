# Blender: noční obrana - věže, světlomet, sklad munice a chitin (low poly, paleta M_Palette, +X = dopředu, 1 jednotka = 1 m).
# Věže mají zvlášť podstavec (origin na zemi) a hlavu (origin v otočném bodě, hra ji natáčí za cílem):
#   SM_TowerAgile_Base/Head   Prachomet: rychlá věž, střílí dávky prachu (hlava ve výšce 1,10 m)
#   SM_TowerHeavy_Base/Head   Těžká věž: pomalý minomet na cihly z lisu (hlava ve výšce 1,05 m)
#   SM_Searchlight_Base/Head  Reflektor: oslní a zpomalí pavouky, nestřílí (hlava ve výšce 2,35 m)
#   SM_AmmoDepot              Sklad munice: prach (sila) a cihly (paleta); zásobuje věže do 15 m
#   SM_Chitin                 úlomek krunýře z pavouka (sbírá se vysavačem)
# Spuštění: blender -b --python make_towers_blender.py   (nebo pip bpy; LUNAR_OUT = složka pro FBX, výchozí ../Art)
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
Y90 = (0, rad(90), 0)
X90 = (rad(90), 0, 0)

def ring(z, r, h, col, verts=12, x=0.0, y=0.0):
    return cyl((x, y, z), r, h, col, verts)

def stripes(z0, z1, r, n, verts=12):
    """Bílo-tmavé výstražné pruhy kolem sloupu."""
    for k in range(n):
        z = z0 + (z1 - z0) * (k + 0.5) / n
        ring(z, r, (z1 - z0) / n * 0.5, "white" if k % 2 == 0 else "dark", verts)

# ---------- Prachomet: podstavec ----------
reset()
cyl((0, 0, 0.06), 0.78, 0.12, "dark", 8)
for k in range(4):                                             # čtyři patky do stran
    a = rad(45 + 90 * k)
    box((0.62 * math.cos(a), 0.62 * math.sin(a), 0.1), (0.42, 0.2, 0.14), "grey", (0, 0, a))
    box((0.82 * math.cos(a), 0.82 * math.sin(a), 0.05), (0.2, 0.26, 0.1), "dark", (0, 0, a))
cone((0, 0, 0.3), 0.55, 0.38, 0.32, "orange", 8)
cyl((0, 0, 0.72), 0.36, 0.56, "orange", 8)
stripes(0.5, 0.95, 0.365, 4, 8)
cyl((0, 0, 1.04), 0.46, 0.1, "dark", 12)                        # otočný věnec
cyl((0, 0, 1.1), 0.4, 0.04, "grey", 12)
cyl((-0.42, 0.28, 0.62), 0.16, 0.62, "blue", 8)                  # nádrž s prachem na boku
cyl((-0.42, 0.28, 0.95), 0.17, 0.06, "dark", 8)
cyl((-0.42, 0.28, 0.3), 0.17, 0.06, "dark", 8)
pipe((-0.42, 0.28, 0.98), (-0.2, 0.15, 1.02), 0.04, "grey")
box((0.37, 0, 0.6), (0.04, 0.26, 0.2), "dark")                   # panel s kontrolkou
box((0.39, 0, 0.64), (0.02, 0.08, 0.06), "blue")
export("SM_TowerAgile_Base")

# ---------- Prachomet: hlava (origin = otočný bod nad věncem) ----------
reset()
box((-0.05, 0, 0.2), (0.74, 0.58, 0.34), "grey")
box((-0.05, 0, 0.4), (0.62, 0.5, 0.08), "dark")
box((0.3, 0, 0.18), (0.12, 0.48, 0.26), "dark")                   # čelní pancíř
for y in (-0.13, 0.13):                                            # dvojitá hlaveň
    pipe((0.3, y, 0.2), (1.02, y, 0.2), 0.055, "grey", 8)
    pipe((0.62, y, 0.2), (0.74, y, 0.2), 0.072, "dark", 8)
    pipe((0.94, y, 0.2), (1.06, y, 0.2), 0.08, "orange", 8)       # tryska
box((0.2, 0, 0.45), (0.14, 0.12, 0.08), "blue")                    # senzor
cone((-0.38, 0, 0.58), 0.26, 0.1, 0.3, "sand", 8, (math.pi, 0, 0))  # násypka prachu vzadu
cyl((-0.38, 0, 0.74), 0.28, 0.04, "dark", 8)
for y in (-0.31, 0.31):
    box((-0.05, y, 0.2), (0.5, 0.04, 0.2), "orange")               # boční lišty
export("SM_TowerAgile_Head")

# ---------- Těžká věž: podstavec ----------
reset()
box((0, 0, 0.06), (2.0, 2.0, 0.12), "dark")
cone((0, 0, 0.5), 1.2, 0.9, 0.78, "grey", 4, (0, 0, rad(45)))        # zkosený bunkr
box((0, 0, 0.5), (1.26, 1.26, 0.12), "orange")
for k in range(4):                                                  # nýty / bloky v rozích
    a = rad(45 + 90 * k)
    box((0.86 * math.cos(a), 0.86 * math.sin(a), 0.2), (0.22, 0.22, 0.3), "dark", (0, 0, a))
cyl((0, 0, 0.95), 0.72, 0.12, "dark", 14)
cyl((0, 0, 1.03), 0.64, 0.05, "grey", 14)
box((-0.72, 0, 0.68), (0.36, 0.56, 0.5), "dark", (0, rad(-20), 0))  # skluz na cihly vzadu
box((-0.82, 0, 0.98), (0.3, 0.62, 0.06), "orange", (0, rad(-20), 0))
for k in range(3):
    box((-0.74 + 0.03 * k, -0.12 + 0.12 * k, 0.94 + 0.02 * k), (0.12, 0.09, 0.06), "sand", (0, rad(-20), 0))
box((0.62, 0.4, 0.42), (0.04, 0.3, 0.2), "white")                    # výstražná cedule
box((0.64, 0.4, 0.42), (0.02, 0.2, 0.06), "dark")
export("SM_TowerHeavy_Base")

# ---------- Těžká věž: hlava ----------
reset()
box((-0.1, 0, 0.32), (1.2, 1.0, 0.58), "grey")
box((-0.1, 0, 0.64), (1.0, 0.84, 0.08), "dark")
box((0.56, 0, 0.3), (0.14, 0.9, 0.5), "orange", (0, rad(-12), 0))    # šikmý čelní štít
pipe((0.4, 0, 0.34), (1.75, 0, 0.34), 0.17, "dark", 10)               # hlaveň
pipe((0.5, 0, 0.34), (0.95, 0, 0.34), 0.21, "grey", 10)
box((1.78, 0, 0.34), (0.22, 0.46, 0.3), "grey")                         # úsťová brzda
for y in (-0.17, 0.17):
    box((1.78, y, 0.34), (0.24, 0.05, 0.2), "dark")
for y in (-0.56, 0.56):                                                 # zásobníky cihel po stranách
    box((-0.25, y, 0.3), (0.6, 0.14, 0.42), "dark")
    for i in range(3):
        for j in range(2):
            box((-0.43 + 0.18 * i, y * 1.06, 0.18 + 0.2 * j), (0.15, 0.06, 0.08), "orange")
box((-0.6, 0, 0.75), (0.2, 0.2, 0.14), "blue")                           # zaměřovač
pipe((-0.6, 0, 0.82), (-0.6, 0, 1.12), 0.02, "grey", 6)
export("SM_TowerHeavy_Head")

# ---------- Reflektor: stojan ----------
reset()
cyl((0, 0, 0.05), 0.95, 0.1, "dark", 10)
hub = (0, 0, 1.95)
for k in range(3):                                                       # trojnožka
    a = rad(90 + 120 * k)
    limb((0.82 * math.cos(a), 0.82 * math.sin(a), 0.1), hub, 0.1, "orange")
    box((0.82 * math.cos(a), 0.82 * math.sin(a), 0.08), (0.26, 0.26, 0.08), "dark", (0, 0, a))
cyl((0, 0, 1.98), 0.18, 0.22, "dark", 10)
cyl((0, 0, 2.18), 0.08, 0.3, "grey", 8)
cyl((0, 0, 2.33), 0.22, 0.05, "dark", 10)
box((0.45, -0.2, 0.32), (0.5, 0.36, 0.44), "orange")                    # agregát dole
box((0.45, -0.2, 0.56), (0.42, 0.3, 0.05), "dark")
for k in range(3):
    box((0.71, -0.32 + 0.12 * k, 0.32), (0.02, 0.05, 0.3), "dark")
pipe((0.45, -0.02, 0.4), (0.08, 0.02, 1.85), 0.025, "dark", 6)          # kabel
export("SM_Searchlight_Base")

# ---------- Reflektor: hlava (origin = čep, 2,35 m nad zemí) ----------
reset()
for y in (-0.5, 0.5):                                                     # třmen
    box((0, y, 0.22), (0.12, 0.08, 0.5), "orange")
box((0, 0, -0.02), (0.16, 1.08, 0.08), "orange")
cyl((0, 0, 0.38), 0.44, 0.7, "grey", 14, Y90)                             # buben světla
cyl((0.37, 0, 0.38), 0.5, 0.08, "dark", 14, Y90)                         # rámeček
cyl((0.42, 0, 0.38), 0.42, 0.02, "white", 14, Y90)                       # sklo (ve hře svítí)
for k in range(4):                                                        # mřížka přes sklo
    box((0.44, -0.27 + 0.18 * k, 0.38), (0.02, 0.02, 0.82), "dark")
for k in range(5):                                                        # chladicí žebra vzadu
    cyl((-0.3 - 0.05 * k, 0, 0.38), 0.4 - 0.03 * k, 0.025, "dark", 14, Y90)
box((-0.05, 0, 0.84), (0.32, 0.12, 0.06), "dark")                          # madlo
for x in (-0.17, 0.07):
    box((x, 0, 0.8), (0.04, 0.1, 0.08), "dark")
export("SM_Searchlight_Head")

# ---------- Sklad munice ----------
reset()
box((0, 0, 0.07), (2.6, 2.4, 0.14), "dark")
box((-0.3, -0.2, 0.62), (1.5, 1.5, 0.96), "grey")                          # hlavní kontejner
for x, y in ((-1.05, -0.95), (0.45, -0.95), (-1.05, 0.55), (0.45, 0.55)):
    box((x, y, 0.62), (0.1, 0.1, 1.0), "orange")                            # rohové sloupky
for z in (0.16, 1.1):
    box((-0.3, -0.2, z), (1.6, 1.6, 0.08), "orange")
box((-0.3, -0.98, 0.62), (1.1, 0.04, 0.5), "dark")                          # dveře
box((-0.3, -1.0, 0.62), (0.9, 0.02, 0.06), "white")
cone((-0.3, -0.2, 1.42), 0.62, 0.22, 0.5, "sand", 8, (math.pi, 0, 0))       # násypka nahoře (pás do ní sype)
cyl((-0.3, -0.2, 1.68), 0.64, 0.05, "dark", 8)
cyl((0.85, 0.6, 1.05), 0.42, 1.8, "white", 12)                              # silo na prach
cyl((0.85, 0.6, 1.98), 0.44, 0.08, "dark", 12)
cone((0.85, 0.6, 2.16), 0.44, 0.08, 0.3, "grey", 12)
box((0.85, 0.18, 1.0), (0.12, 0.04, 1.2), "blue")                            # průhled (stav prachu)
for z in (0.4, 1.0, 1.6):
    cyl((0.85, 0.6, z), 0.435, 0.05, "orange", 12)
pipe((0.85, 0.6, 1.9), (-0.05, -0.05, 1.55), 0.06, "grey", 8)               # přepad do násypky
box((0.85, -0.65, 0.2), (0.86, 0.86, 0.12), "sand")                          # paleta s cihlami
for i in range(3):
    for j in range(2):
        for k in range(2):
            box((0.62 + 0.23 * i, -0.85 + 0.4 * j, 0.33 + 0.14 * k), (0.2, 0.36, 0.12), "orange")
cyl((-1.05, 0.55, 1.4), 0.03, 0.6, "grey", 6)                                 # anténa se světlem
ico((-1.05, 0.55, 1.74), (0.06, 0.06, 0.06), "blue", 1)
export("SM_AmmoDepot")

# ---------- chitin: zahnutý úlomek krunýře (střed na zemi) ----------
reset()
for k in range(4):
    a = rad(-30 + 20 * k)
    box((0.04 * k - 0.06, 0, 0.06 + 0.035 * k), (0.2 - 0.03 * k, 0.26 - 0.04 * k, 0.03), "dark", (0, a * 0.7, rad(12 * k)))
cone((0.05, 0, 0.16), 0.05, 0.0, 0.18, "dark", 5, (0, rad(-55), 0))             # hrot
box((-0.02, 0, 0.11), (0.16, 0.02, 0.012), "blue", (0, rad(-12), 0))           # světélkující žilka
export("SM_Chitin")
