# Blender: vozidla a garáž pro Lunar Dust Co. (planeta). SM_Sweeper = malý zametač (1,7 x 1,05 x 1,2 m, jede k +X), SM_Garage = garáž
# 4,4 x 5 x 3 m s vraty k +X a terminálem vpravo od vrat. Stejné pomocné funkce a paleta jako make_models_v3_blender.py; původ na zemi.
# Spuštění: blender -b --python make_vehicles_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
X90 = (rad(90), 0, 0)   # válec s osou podél Y (kola)
Y90 = (0, rad(90), 0)   # válec s osou podél X

# ---------- zametač: oranžový podvozek, bílá kabina se sklem, zásobník vzadu, dva rotační kartáče a sací hubice vpředu ----------
reset()
box((0, 0, 0.33), (1.5, 0.95, 0.3), "orange")                 # podvozek
box((0, 0, 0.17), (1.56, 0.99, 0.06), "dark")                 # spodní lem
for x in (-0.48, 0.48):
    for y in (-0.5, 0.5):
        cyl((x, y, 0.17), 0.17, 0.12, "dark", 12, X90)         # kola
        cyl((x, y * 1.13, 0.17), 0.07, 0.02, "white", 8, X90)  # poklice
box((0.22, 0, 0.78), (0.6, 0.86, 0.6), "white")               # kabina
box((0.53, 0, 0.84), (0.02, 0.72, 0.36), "blue")              # čelní sklo
for y in (-0.44, 0.44):
    box((0.22, y, 0.85), (0.45, 0.02, 0.32), "blue")           # boční okna
box((0.22, 0, 1.1), (0.66, 0.9, 0.05), "white")               # střecha
cyl((0.22, 0, 1.17), 0.07, 0.09, "orange", 10)                # maják
box((-0.43, 0, 0.74), (0.6, 0.9, 0.52), "white")              # zásobník
box((-0.43, 0, 0.93), (0.62, 0.92, 0.06), "orange")           # pruh na zásobníku
box((-0.74, 0, 0.74), (0.02, 0.6, 0.3), "dark")               # výsypné dvířko
for y in (-0.3, 0.3):
    cyl((0.8, y, 0.04), 0.22, 0.04, "orange", 14)              # štětiny kartáče
    cyl((0.8, y, 0.09), 0.1, 0.07, "dark", 10)                 # hlava kartáče
box((0.72, 0, 0.11), (0.18, 0.78, 0.12), "dark")              # sací hubice
pipe((0.7, 0.4, 0.2), (-0.15, 0.4, 0.62), 0.05, "grey")       # sací hadice do zásobníku
for y in (-0.33, 0.33):
    box((0.76, y, 0.4), (0.03, 0.14, 0.07), "white")           # světla
pipe((-0.66, 0.36, 1.0), (-0.66, 0.36, 1.45), 0.012, "grey")  # anténa
export("SM_Sweeper")

# ---------- garáž: bílé stěny s oranžovým pruhem, rolovací vrata k +X, okna, terminál, střecha s klimatizací a majákem ----------
reset()
box((0, 0, 0.05), (4.6, 5.2, 0.1), "grey")                    # podlaha
box((-2.1, 0, 1.4), (0.2, 5.0, 2.8), "white")                 # zadní stěna
for y in (-2.4, 2.4):
    box((0, y, 1.4), (4.4, 0.2, 2.8), "white")                 # boční stěny
    box((0, y * 1.046, 2.3), (4.4, 0.02, 0.18), "orange")      # pruh
    box((0.4, y * 1.046, 1.6), (1.4, 0.02, 0.55), "blue")      # okno
for y in (-2.0, 2.0):
    box((2.1, y, 1.4), (0.2, 1.0, 2.8), "white")               # sloupy vedle vrat
    box((2.21, y, 2.3), (0.02, 1.0, 0.18), "orange")
box((-2.21, 0, 2.3), (0.02, 5.0, 0.18), "orange")
box((2.1, 0, 2.6), (0.2, 3.0, 0.4), "white")                  # nadpraží
box((2.22, 0, 2.62), (0.03, 2.4, 0.26), "orange")             # cedule nad vraty
box((2.12, 0, 1.2), (0.08, 3.0, 2.4), "grey")                 # rolovací vrata
for k in range(6):
    box((2.17, 0, 0.25 + 0.4 * k), (0.02, 2.96, 0.04), "dark") # lamely vrat
for y in (-1.52, 1.52):
    box((2.2, y, 1.2), (0.08, 0.06, 2.4), "orange")            # rám vrat
box((2.2, 0, 2.42), (0.08, 3.1, 0.06), "orange")
box((0, 0, 2.85), (4.6, 5.2, 0.1), "white")                   # střecha
box((0, 0, 2.93), (4.7, 5.3, 0.06), "orange")                 # lem střechy
box((-1.0, 1.2, 3.15), (1.0, 0.8, 0.4), "grey")               # klimatizace
cyl((-1.0, 1.2, 3.36), 0.25, 0.04, "dark", 12)                # ventilátor
cyl((2.0, 0, 3.05), 0.09, 0.12, "orange", 10)                 # maják
pipe((-1.4, -1.6, 2.96), (-1.4, -1.6, 3.6), 0.03, "grey")     # stožár antény
cone((-1.4, -1.6, 3.7), 0.35, 0.05, 0.18, "white", 12, (rad(150), 0, 0)) # parabola
box((2.5, -2.05, 0.6), (0.3, 0.5, 1.2), "white")              # terminál vpravo od vrat
box((2.66, -2.05, 1.05), (0.02, 0.4, 0.3), "blue")            # obrazovka
box((2.66, -2.05, 0.75), (0.02, 0.36, 0.06), "orange")        # klávesnice
export("SM_Garage")
