# Blender: technopunkové „serepetičky“ na vnějšek základny (paleta M_Palette, metry; u zdi: předek od zdi k +X, podél zdi Y, origin na líci zdi).
#   SM_GrTank     nádrž na střechu (průměr 1,4 m, výška 2,2 m): obruče, ventily, nožky, žebřík, trubka dolů
#   SM_GrBox      rozvodná skříň na zeď (0,9 x 0,5 x 1,2 m): dvířka, budíky, svazky trubek do zdi, kabelové vývody (origin = líc zdi, dno)
#   SM_GrFan      klimatizační jednotka s ventilátorem (1,4 x 1,0 x 0,9 m), mřížka a lopatky, výfuk
#   SM_GrCatwalk  3 m lávka na konzolách se zábradlím (origin = líc zdi, podlaha lávky)
#   SM_GrLadder   4 m žebřík s ochranným košem (origin = líc zdi, dole)
#   SM_GrMast     příhradový stožár 6 m s anténami a talířem
#   SM_GrSign     rám neonové cedule 2,4 x 0,8 m na konzolách (svítivou plochu dá hra), origin = líc zdi, spodek
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
Y90 = (0, rad(90), 0); X90 = (rad(90), 0, 0)

reset()                                                                         # nádrž
cyl((0, 0, 1.2), 0.7, 1.8, "grey", 16)
cyl((0, 0, 2.15), 0.5, 0.1, "grey", 16); cyl((0, 0, 0.25), 0.5, 0.1, "grey", 16)
for z in (0.5, 1.2, 1.9): cyl((0, 0, z), 0.73, 0.08, "orange" if z == 1.2 else "dark", 16)
for a in range(4):
    x, y = 0.5 * math.cos(a * math.pi / 2 + 0.6), 0.5 * math.sin(a * math.pi / 2 + 0.6)
    pipe((x, y, 0.3), (x * 1.2, y * 1.2, 0.0), 0.05, "dark")
cyl((0, 0, 2.28), 0.12, 0.16, "dark", 8); cyl((0, 0, 2.4), 0.2, 0.04, "orange", 8)   # ventil nahoře
pipe((0.7, 0, 0.8), (1.1, 0, 0.8), 0.07, "dark"); pipe((1.1, 0, 0.8), (1.1, 0, 0.0), 0.07, "dark")
cyl((0.85, 0, 0.8), 0.12, 0.04, "orange", 10, Y90)
for k in range(8): box((-0.75, 0.0, 0.3 + k * 0.25), (0.04, 0.4, 0.03), "dark")   # žebřík
for s in (-1, 1): box((-0.75, s * 0.2, 1.2), (0.04, 0.04, 2.0), "dark")
box((0.5, 0.45, 1.5), (0.06, 0.25, 0.18), "white")                                  # tabulka
export("SM_GrTank")

reset()                                                                         # rozvodná skříň
box((0.25, 0, 0.6), (0.5, 0.9, 1.2), "grey")
box((0.51, -0.2, 0.62), (0.02, 0.4, 1.0), "dark"); box((0.51, 0.24, 0.62), (0.02, 0.36, 1.0), "grey")
for y, z in ((-0.2, 0.9), (-0.2, 0.6)): cyl((0.53, y, z), 0.09, 0.03, "white", 12, Y90); box((0.55, y, z + 0.02), (0.01, 0.01, 0.07), "orange")   # budíky
box((0.53, 0.24, 0.62), (0.03, 0.04, 0.14), "orange")                               # páčka
box((0.25, 0, 1.24), (0.56, 0.96, 0.06), "dark")
for k, y in enumerate((-0.32, -0.12, 0.1, 0.3)):                                   # trubky nahoru do zdi
    pipe((0.25, y, 1.25), (0.25, y, 1.6 + 0.1 * k), 0.035, "dark" if k % 2 else "orange")
    pipe((0.25, y, 1.6 + 0.1 * k), (0.0, y, 1.6 + 0.1 * k), 0.035, "dark" if k % 2 else "orange")
for y in (-0.3, 0.0, 0.3): pipe((0.3, y, 0.0), (0.3, y, -0.6), 0.025, "dark")        # kabely dolů do země
export("SM_GrBox")

reset()                                                                         # klimatizace
box((0, 0, 0.45), (1.0, 1.4, 0.9), "grey")
cyl((0.51, 0, 0.45), 0.36, 0.03, "dark", 18, Y90)
for k in range(5): box((0.53, 0, 0.45), (0.01, 0.62, 0.05), "dark", (rad(36 * k), 0, 0))   # lopatky
cyl((0.535, 0, 0.45), 0.08, 0.02, "orange", 10, Y90)
for k in range(6): box((0.535, 0, 0.17 + k * 0.11), (0.01, 0.74, 0.015), "white")   # mřížka
for k in range(7): box((0, -0.71, 0.15 + k * 0.1), (0.8, 0.01, 0.04), "dark")       # žebrování boku
pipe((-0.3, 0.4, 0.9), (-0.3, 0.4, 1.4), 0.09, "dark"); cyl((-0.3, 0.4, 1.45), 0.14, 0.05, "dark", 10)   # výfuk
for x in (-0.4, 0.4):
    for y in (-0.6, 0.6): box((x, y, 0.02), (0.1, 0.1, 0.04), "dark")
export("SM_GrFan")

reset()                                                                         # lávka
box((0.45, 0, -0.03), (0.9, 3.0, 0.06), "dark")
for k in range(15): box((0.45, -1.4 + k * 0.2, 0.005), (0.86, 0.02, 0.02), "grey")   # rošt
for y in (-1.3, 0.0, 1.3): pipe((0.0, y, -0.6), (0.85, y, -0.05), 0.04, "grey")     # konzole
for y in (-1.45, -0.5, 0.5, 1.45): box((0.88, y, 0.5), (0.04, 0.04, 1.0), "grey")  # zábradlí
box((0.88, 0, 1.0), (0.05, 3.0, 0.05), "orange"); box((0.88, 0, 0.55), (0.03, 3.0, 0.03), "grey")
box((0.88, 0, 0.08), (0.02, 3.0, 0.12), "orange")
export("SM_GrCatwalk")

reset()                                                                         # žebřík s košem
for s in (-1, 1): box((0.2, s * 0.22, 2.0), (0.05, 0.05, 4.0), "grey")
for k in range(13): box((0.2, 0, 0.25 + k * 0.3), (0.04, 0.44, 0.03), "dark")
for k in range(5):
    z = 1.8 + k * 0.5
    for a in range(7):
        a0, a1 = math.pi * a / 7 - math.pi / 2, math.pi * (a + 1) / 7 - math.pi / 2
        pipe((0.2 + 0.35 * math.cos(a0), 0.35 * math.sin(a0), z), (0.2 + 0.35 * math.cos(a1), 0.35 * math.sin(a1), z), 0.015, "orange")
for a in (-1.2, 0, 1.2): pipe((0.2 + 0.35 * math.cos(a), 0.35 * math.sin(a), 1.8), (0.2 + 0.35 * math.cos(a), 0.35 * math.sin(a), 4.0), 0.015, "grey")
for z in (0.5, 3.5): box((0.08, 0, z), (0.16, 0.5, 0.05), "dark")
export("SM_GrLadder")

reset()                                                                         # příhradový stožár
for a in range(3):
    x, y = 0.3 * math.cos(a * 2.094), 0.3 * math.sin(a * 2.094)
    pipe((x, y, 0), (x * 0.4, y * 0.4, 6.0), 0.03, "grey")
for k in range(12):                                                              # příčky a diagonály
    z0, z1 = k * 0.5, (k + 1) * 0.5
    for a in range(3):
        f0, f1 = 1 - 0.6 * z0 / 6, 1 - 0.6 * z1 / 6
        p0 = (0.3 * f0 * math.cos(a * 2.094), 0.3 * f0 * math.sin(a * 2.094), z0)
        p1 = (0.3 * f1 * math.cos((a + 1) * 2.094), 0.3 * f1 * math.sin((a + 1) * 2.094), z1)
        pipe(p0, p1, 0.012, "grey")
cyl((0, 0, 6.3), 0.03, 0.6, "dark", 6); cyl((0, 0, 6.65), 0.05, 0.06, "orange", 8)
for z, l in ((5.0, 0.9), (5.5, 0.6)): box((0, 0, z), (l, 0.04, 0.04), "dark")
cyl((0.3, 0, 4.2), 0.5, 0.08, "white", 16, (0, rad(70), 0)); cyl((0.38, 0, 4.2), 0.03, 0.4, "dark", 6, (0, rad(70), 0))   # talíř
box((0.15, 0.15, 2.0), (0.16, 0.12, 0.3), "dark")                                   # skříňka
export("SM_GrMast")

reset()                                                                         # rám neonové cedule
box((0.45, 0, 0.4), (0.12, 2.4, 0.8), "dark")
for z in (0.02, 0.78): box((0.52, 0, z), (0.06, 2.46, 0.05), "grey")
for y in (-1.21, 1.21): box((0.52, y, 0.4), (0.06, 0.05, 0.8), "grey")
for y in (-0.9, 0.9): pipe((0.0, y, 0.6), (0.4, y, 0.6), 0.03, "dark"); pipe((0.0, y, 0.1), (0.4, y, 0.3), 0.03, "dark")
pipe((0.4, 1.0, 0.8), (0.4, 1.0, 1.3), 0.02, "dark")
export("SM_GrSign")
