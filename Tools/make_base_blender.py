# Blender: přestavba interiéru základny (Alien Isolation / Dead Space) a automat. Paleta M_Palette, metry, předek (do místnosti) k +X,
# podél zdi = Y, origin na zemi u líce zdi. Svítící části (displeje, kontrolky, světla) přidává hra jako primitiva.
#   SM_Vending    automat 1,0 x 0,8 x 2,05 m: tmavá výloha se spirálami, ovládací sloupek, výdejní šachta, cedule nahoře, promáčkliny
#   SM_WallDado   obklad spodku zdi 1,0 m široký, 1,05 m vysoký: zapuštěné panely, mřížka, nýty, kopačka
#   SM_Column     nosný sloup u zdi 0,5 m, výška 6,4 m: žebra, šrouby, hydraulika, výstražný sokl
#   SM_WinFrame   masivní rám okna (otvor 2,8 x 1,2 m) skrz zeď 20 cm, zevnitř i zvenku, rohové výztuhy
#   SM_CageLamp   průmyslová lampa v kleci na tyči (svítí hra), origin = úchyt u stropu, visí k -Z
#   SM_PipeRun    2 m svazek tří trubek s objímkami (jde podél Y), origin na líci zdi
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
Y90 = (0, rad(90), 0); X90 = (rad(90), 0, 0)

# ---------- automat ----------
reset()
W, D, H = 1.0, 0.8, 2.05
box((0, 0, 0.06), (D, W, 0.12), "dark")                                         # sokl
box((-0.05, 0, 1.0), (D - 0.1, W, 1.8), "grey")                                # tělo
box((0, 0, 1.97), (D, W + 0.04, 0.16), "grey")                                 # hlava (cedule: hra)
box((D / 2 - 0.08, -0.12, 1.15), (0.04, 0.68, 1.2), "dark")                    # výloha (sklo tmavé)
for r in range(4):                                                              # police se spirálami
    z = 0.68 + r * 0.3
    box((D / 2 - 0.2, -0.12, z), (0.3, 0.66, 0.02), "grey")
    for c in range(4):
        y = -0.4 + c * 0.16
        for k in range(3): cyl((D / 2 - 0.3 + k * 0.08, y, z + 0.06), 0.045, 0.01, "white", 8, Y90)
        box((D / 2 - 0.26, y, z + 0.09), (0.1, 0.09, 0.12), ("orange", "white", "blue", "sand")[(r + c) % 4])
box((D / 2 - 0.05, 0.36, 1.15), (0.06, 0.24, 1.2), "grey")                     # ovládací sloupek
for r in range(4):
    for c in range(3): box((D / 2 - 0.01, 0.29 + c * 0.065, 1.05 + r * 0.06), (0.02, 0.05, 0.045), "white")   # klávesnice
box((D / 2 - 0.01, 0.36, 1.48), (0.02, 0.18, 0.12), "dark")                    # displej (svítí hra)
box((D / 2 - 0.01, 0.36, 0.88), (0.02, 0.04, 0.1), "dark")                     # mincovník
box((D / 2 - 0.02, 0.0, 0.33), (0.06, 0.9, 0.34), "dark")                     # výdejní šachta
box((D / 2 + 0.02, 0.0, 0.33), (0.03, 0.74, 0.2), "grey", (0, rad(-12), 0))    # klapka
for s in (-1, 1):
    box((0, s * (W / 2 + 0.01), 1.6), (0.5, 0.02, 0.08), "orange")             # boční pruh
    for k in range(6): box((-0.15, s * (W / 2 + 0.01), 0.4 + k * 0.08), (0.36, 0.02, 0.03), "dark")   # větrání
box((D / 2 + 0.01, -0.3, 0.75), (0.03, 0.16, 0.1), "grey", (rad(9), 0, rad(14)))  # promáčklina (od kopanců)
box((D / 2 + 0.01, 0.1, 0.62), (0.03, 0.2, 0.08), "grey", (rad(-7), 0, rad(-10)))
for (y, z) in ((-0.42, 1.92), (0.42, 1.92), (-0.42, 0.18), (0.42, 0.18)): cyl((D / 2 + 0.01, y, z), 0.02, 0.02, "dark", 6, Y90)   # šrouby
pipe((-D / 2 + 0.05, 0.3, 0.2), (-D / 2 - 0.08, 0.3, 0.02), 0.02, "dark")      # kabel do zdi
export("SM_Vending")

# ---------- obklad spodku zdi ----------
reset()
box((0.02, 0, 0.525), (0.04, 1.0, 1.05), "grey")                               # deska
box((0.05, 0, 0.06), (0.04, 1.0, 0.12), "dark")                                # kopačka
box((0.045, 0, 1.03), (0.05, 1.0, 0.05), "white")                              # horní lišta
for z0, h in ((0.2, 0.32), (0.6, 0.36)):                                         # zapuštěné panely
    box((0.042, 0, z0 + h / 2), (0.01, 0.82, h), "dark")
    box((0.046, 0, z0 + h / 2), (0.01, 0.76, h - 0.06), "grey")
for k in range(5): box((0.05, -0.2 + k * 0.1, 0.36), (0.012, 0.04, 0.18), "dark")   # mřížka
for y in (-0.45, 0.45):
    for z in (0.17, 0.95): cyl((0.05, y, z), 0.012, 0.01, "white", 6, Y90)        # nýty
export("SM_WallDado")

# ---------- nosný sloup ----------
reset()
Hc = 6.4
box((0.1, 0, Hc / 2), (0.2, 0.5, Hc), "grey")                                   # jádro
for s in (-1, 1): box((0.17, s * 0.22, Hc / 2), (0.14, 0.06, Hc), "dark")      # boční žebra
for k in range(9): box((0.2, 0, 0.5 + k * 0.7), (0.06, 0.42, 0.06), "white")   # příčná žebra
for k in range(9):
    for s in (-1, 1): cyl((0.235, s * 0.15, 0.5 + k * 0.7), 0.018, 0.015, "dark", 6, Y90)  # šrouby
box((0.15, 0, 0.35), (0.3, 0.56, 0.7), "dark")                                  # sokl
for k in range(5): box((0.305, -0.2 + k * 0.1, 0.35), (0.01, 0.06, 0.66), "orange", (rad(30), 0, 0))   # výstražné pruhy
cyl((0.3, 0.12, 1.6), 0.035, 1.6, "white", 8)                                   # hydraulika
cyl((0.3, 0.12, 2.5), 0.05, 0.5, "dark", 8)
box((0.3, 0.12, 3.1), (0.1, 0.12, 0.08), "dark")
box((0.24, -0.1, 4.6), (0.1, 0.3, 0.6), "dark")                                 # rozvodná skříňka
box((0.3, -0.1, 4.65), (0.02, 0.22, 0.4), "grey")
box((0.2, 0, Hc - 0.15), (0.3, 0.6, 0.3), "dark")                               # hlavice
export("SM_Column")

# ---------- rám okna ----------
reset()
OW, OH, T = 2.8, 1.2, 0.2                                                       # otvor, tloušťka zdi; origin = střed spodní hrany otvoru v ose zdi
for sx in (-1, 1):                                                              # zevnitř (+X) i zvenku (-X)
    x = sx * (T / 2 + 0.04)
    box((x, 0, -0.07), (0.08, OW + 0.3, 0.14), "dark")
    box((x, 0, OH + 0.07), (0.08, OW + 0.3, 0.14), "dark")
    for s in (-1, 1): box((x, s * (OW / 2 + 0.07), OH / 2), (0.08, 0.14, OH + 0.28), "dark")
    for (y, z) in ((-1, 0), (1, 0), (-1, 1), (1, 1)):                           # rohové výztuhy
        box((x + sx * 0.02, y * (OW / 2 - 0.08), z * OH + (0.08 if z == 0 else -0.08)), (0.06, 0.24, 0.06), "grey", (rad(45 * y * (1 if z else -1)), 0, 0))
    for k in range(7): cyl((x + sx * 0.045, -OW / 2 + k * OW / 6, -0.07), 0.016, 0.01, "white", 6, Y90)
box((0, 0, -0.01), (T + 0.02, OW, 0.02), "grey")                                # parapet v otvoru
box((0, 0, OH + 0.01), (T + 0.02, OW, 0.02), "grey")
for s in (-1, 1): box((0, s * (OW / 2 + 0.01), OH / 2), (T + 0.02, 0.02, OH), "grey")
box((0, 0, OH / 2), (0.03, 0.06, OH), "dark")                                   # příčka skla
box((T / 2 + 0.1, 0, -0.18), (0.14, OW * 0.9, 0.06), "orange")                 # cedule pod oknem (text hra)
export("SM_WinFrame")

# ---------- lampa v kleci ----------
reset()
cyl((0, 0, -0.05), 0.06, 0.1, "dark", 8)                                        # úchyt
pipe((0, 0, -0.1), (0, 0, -0.75), 0.015, "dark")                                # tyč
cyl((0, 0, -0.8), 0.22, 0.1, "grey", 12)                                        # stínítko
cyl((0, 0, -0.86), 0.17, 0.03, "white", 12)                                     # difuzor (svítí hra)
for k in range(6):
    a = k * math.pi / 3
    pipe((0.22 * math.cos(a), 0.22 * math.sin(a), -0.82), (0.14 * math.cos(a), 0.14 * math.sin(a), -1.05), 0.008, "dark")
cyl((0, 0, -1.05), 0.14, 0.01, "dark", 12)
export("SM_CageLamp")

# ---------- svazek trubek ----------
reset()
for k, (x, z, r, c) in enumerate(((0.1, 0.0, 0.06, "grey"), (0.1, 0.16, 0.045, "dark"), (0.22, 0.08, 0.035, "orange"))):
    pipe((x, -1.0, z), (x, 1.0, z), r, c, 10)
for y in (-0.7, 0.7):                                                           # objímky a konzole
    box((0.07, y, 0.08), (0.14, 0.06, 0.32), "dark")
    for (x, z, r) in ((0.1, 0.0, 0.07), (0.1, 0.16, 0.055), (0.22, 0.08, 0.045)): cyl((x, y, z), r, 0.04, "white", 10, X90)
box((0.15, 0.0, 0.0), (0.05, 0.09, 0.09), "dark")                               # ventil
cyl((0.2, 0.0, 0.0), 0.06, 0.015, "orange", 10, Y90)
export("SM_PipeRun")
