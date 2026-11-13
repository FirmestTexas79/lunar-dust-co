# Blender: stanice NÁSTROJE a VYLEPŠENÍ v hororovém PS1 stylu (zapečené špinavé barvy + AO jako vrak). Metry, +X = k hráči, origin na podlaze.
#   SM_Shop_Tools    otlučený pult s mříží (prohnuté pruty, okénko), nástěnka s dírkami a visícími nástroji (jeden obrys prázdný, rudý),
#                    zvonek, hrnek, krabice, výstražné pruhy, šmouha od ruky, cedulky s cenou
#   SM_Shop_Upgrade  ponk se svěrákem, bednou na nářadí, rozebranou helmou s prasklým hledím, nástěnka s výkresy a kabely
#   SM_Shop_ArmA     robotické rameno: spodní díl (otáčí se v ramenním kloubu, origin = kloub, nahoru +Z 0,6 m)
#   SM_Shop_ArmB     předloktí s klepetem (origin = loketní kloub, dopředu +X 0,5 m)
#   SM_Shop_Lamp     visící lampa se stínítkem (origin = závěs, dolů -Z 0,9 m)
#   SM_Receiver      PŘIJÍMAČ PRACHU (nahrazuje SM_Deposit, stejné kotvy): rezavá mřížová plošina, válcová násypka s průzorem
#                    (vidět prach uvnitř), sání s ohnutou mříží a zuby z plechu, žlab, manometr, ventilové kolo, výstražná cedule,
#                    trubka ke stropu (6,4 m), škrábance a otisky rukou kolem sání
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
_dig = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_dig_blender.py"), encoding="utf-8").read().split("# ---------------- MAGNET")[0]
exec(compile(_dig.split("random.seed(211)")[1], "dig_helpers", "exec"))
NEW = {"rust": ((0.11, 0.07), (0.32, 0.16, 0.07)), "blood": ((0.13, 0.07), (0.22, 0.02, 0.02)), "paper": ((0.15, 0.07), (0.62, 0.56, 0.42)),
       "green": ((0.17, 0.07), (0.12, 0.17, 0.14)), "steel": ((0.19, 0.07), (0.25, 0.26, 0.27))}
for k, (uv, c) in NEW.items(): CELL[k] = uv; COLS[k] = c
R = random.Random(7)
Y90 = (0, rad(90), 0)

def stripes(x, y0, y1, z, h):
    n = int((y1 - y0) / 0.16)
    for k in range(n): box((x, y0 + 0.08 + k * 0.16, z), (0.02, 0.08, h), "orange" if k % 2 else "dark", (rad(25), 0, 0))

def tools():
    jag(box((0, 0, 0.48), (0.9, 3.0, 0.96), "steel"), 0.012, 1)                  # pult (otlučený plech)
    for y in (-1.0, 0.0, 1.0): box((0.452, y, 0.5), (0.01, 0.9, 0.8), "grey")    # dvířka pultu
    for y in (-1.0, 0.0, 1.0): box((0.46, y + 0.3, 0.55), (0.02, 0.04, 0.12), "dark")
    box((0, 0, 0.99), (1.0, 3.1, 0.06), "orange")                                 # deska
    for k in range(9): box((R.uniform(-0.4, 0.4), R.uniform(-1.4, 1.4), 1.022), (R.uniform(0.05, 0.2), R.uniform(0.01, 0.03), 0.003), "dark", (0, 0, R.uniform(0, 3)))  # rýhy
    stripes(0.455, -1.5, 1.5, 0.08, 0.14)
    for k in range(7): box((0.457, R.uniform(-1.4, 1.4), 0.75), (0.004, R.uniform(0.02, 0.05), R.uniform(0.2, 0.5)), "rust")   # rezavé stružky
    for k in range(5): box((0.459, -0.15 + k * 0.05, 0.86 - k * 0.07), (0.005, 0.035, 0.09), "blood", (rad(10), 0, 0))   # šmouha od ruky
    box((0.459, 0.0, 0.62), (0.005, 0.1, 0.12), "blood")
    for k in range(21):                                                           # mříž nad pultem
        y = -1.5 + k * 0.15
        if abs(y) < 0.4: pipe((0.42, y, 1.45), (0.42, y, 2.15), 0.012, "dark"); continue   # okénko
        a = Vector((0.42, y, 1.02)); b = Vector((0.42, y, 2.15))
        if k in (4, 15): b = Vector((0.5, y + 0.12, 2.1))                         # prohnuté pruty
        pipe(a, b, 0.012, "dark")
    for z in (1.02, 1.45, 2.15): box((0.42, 0, z), (0.04, 3.05, 0.04), "rust")
    box((-0.6, 0, 1.65), (0.1, 3.4, 1.9), "green")                                # nástěnka (perfo)
    for i in range(16):
        for j in range(9): cyl((-0.548, -1.55 + i * 0.205, 0.85 + j * 0.19), 0.012, 0.01, "dark", 6, (0, rad(90), 0))
    for z in (2.62, 0.68): box((-0.56, 0, z), (0.14, 3.5, 0.08), "rust")
    for i in range(6):                                                            # nástroje na háčcích + obrysy
        y = -1.35 + 0.54 * i
        box((-0.545, y, 1.7), (0.004, 0.26, 0.6), "white")                        # obrys
        box((-0.541, y, 1.7), (0.004, 0.24, 0.58), "green")
        if i == 3: box((-0.539, y, 1.7), (0.004, 0.2, 0.5), "blood"); continue     # chybí - jen rudě obtažený
        pipe((-0.53, y, 2.05), (-0.48, y, 2.05), 0.008, "grey")
        if i % 3 == 0: box((-0.5, y, 1.75), (0.03, 0.05, 0.55), "grey"); box((-0.5, y, 1.47), (0.04, 0.16, 0.06), "orange")   # klíč
        elif i % 3 == 1: box((-0.5, y, 1.8), (0.03, 0.04, 0.45), "sand"); box((-0.5, y, 2.0), (0.06, 0.18, 0.08), "dark")       # kladivo
        else: box((-0.5, y, 1.7), (0.02, 0.2, 0.45), "steel"); box((-0.5, y + 0.08, 1.95), (0.04, 0.05, 0.12), "dark")          # pila
    for i in range(4): box((-0.535, -1.2 + i * 0.8, 1.27), (0.01, 0.12, 0.06), "paper")   # cenovky
    box((0.2, 1.2, 1.06), (0.1, 0.1, 0.03), "dark"); ico((0.2, 1.2, 1.1), (0.06, 0.06, 0.04), "steel", 1)   # zvonek
    cyl((-0.2, 1.0, 1.07), 0.045, 0.1, "white", 8); box((-0.2, 1.05, 1.07), (0.02, 0.04, 0.05), "white")   # hrnek
    box((0.05, 0.7, 1.025), (0.2, 0.28, 0.003), "paper", (0, 0, 0.3))              # vzkaz
    jag(box((0.75, 1.75, 0.25), (0.5, 0.45, 0.5), "sand"), 0.03, 3)              # krabice
    box((-0.1, -0.95, 1.07), (0.3, 0.55, 0.07), "dark")                           # podstavec monitoru
    jag(box((-0.12, -0.95, 1.31), (0.42, 0.62, 0.42), "white"), 0.01, 5)          # CRT skříň
    for k in range(6): pipe((-0.4, -1.1 + k * 0.08, 1.15), (-0.55, -1.2 + k * 0.1, 0.1 + k * 0.02), 0.01, "dark")   # kabely

def upgrade():
    jag(box((0, 0, 0.45), (1.0, 2.6, 0.9), "steel"), 0.012, 11)                  # ponk
    box((0, 0, 0.93), (1.1, 2.7, 0.06), "grey")
    stripes(0.505, -1.3, 1.3, 0.08, 0.14)
    for k in range(6): box((0.507, R.uniform(-1.2, 1.2), 0.7), (0.004, R.uniform(0.02, 0.05), R.uniform(0.2, 0.45)), "rust")
    for y in (-0.8, 0.0, 0.8):
        box((0.51, y, 0.62), (0.02, 0.7, 0.22), "grey"); box((0.525, y, 0.62), (0.02, 0.2, 0.03), "dark")   # šuplíky
    box((0.2, 0.85, 1.02), (0.25, 0.14, 0.12), "blue"); box((0.36, 0.85, 1.02), (0.06, 0.2, 0.14), "blue")   # svěrák
    pipe((0.42, 0.85, 1.02), (0.42, 0.85, 0.85), 0.012, "steel")
    jag(box((-0.25, 1.05, 1.08), (0.4, 0.25, 0.25), "orange"), 0.01, 4)           # bedna s nářadím
    box((-0.25, 1.05, 1.21), (0.42, 0.27, 0.02), "dark")
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.17, location=(0.15, 0.25, 1.12)); paint(bpy.context.object, "white")   # helma
    box((0.29, 0.25, 1.13), (0.06, 0.22, 0.14), "dark")
    for k in range(4): box((0.32, 0.22 + k * 0.03, 1.13 + (k % 2) * 0.03), (0.005, 0.07, 0.004), "white", (rad(40 + k * 30), 0, 0))   # praskliny
    for k in range(8): box((R.uniform(-0.3, 0.4), R.uniform(-0.3, 0.6), 0.965), (0.03, 0.01, 0.01), "steel", (0, 0, R.uniform(0, 3)))   # šroubky
    cyl((-0.1, -0.8, 1.0), 0.25, 0.08, "dark", 10)                                # základna ramene
    cyl((-0.1, -0.8, 1.08), 0.12, 0.1, "orange", 10)
    box((-0.55, 0, 1.7), (0.1, 3.0, 1.6), "green")                                # nástěnka
    for i in range(5): box((-0.495, -1.1 + i * 0.5, 1.75 + (i % 2) * 0.2), (0.004, 0.36, 0.48), "paper", (rad(R.uniform(-6, 6)), 0, 0))   # výkresy
    for i in range(5):
        for k in range(4): box((-0.49, -1.1 + i * 0.5 + R.uniform(-0.1, 0.1), 1.72 + (i % 2) * 0.2 + k * 0.08), (0.003, R.uniform(0.1, 0.25), 0.006), "dark")
    jag(box((-0.35, 0.45, 1.52), (0.32, 1.2, 0.75), "white"), 0.008, 6)           # skříň osciloskopu
    for k in range(7): pipe((-0.5, -1.3 + k * 0.35, 2.5), (-0.45, -1.2 + k * 0.33, 0.95 + R.uniform(0, 0.3)), 0.012, "dark")   # kabely
    box((-0.5, 0, 2.6), (0.2, 3.1, 0.12), "rust")

def arm_a():
    cyl((0, 0, 0.0), 0.1, 0.14, "dark", 10, (rad(90), 0, 0))
    jag(box((0, 0, 0.3), (0.12, 0.1, 0.6), "orange"), 0.005, 8)
    for z in (0.12, 0.48): box((0.065, 0, z), (0.01, 0.08, 0.08), "dark")
    pipe((0.07, 0.05, 0.05), (0.07, 0.05, 0.6), 0.012, "dark")
def arm_b():
    cyl((0, 0, 0), 0.08, 0.12, "dark", 10, (rad(90), 0, 0))
    jag(box((0.22, 0, 0), (0.44, 0.08, 0.08), "orange"), 0.004, 9)
    cyl((0.46, 0, 0), 0.05, 0.06, "dark", 8, (0, rad(90), 0))
    for s in (-1, 1): box((0.53, s * 0.035, 0.0), (0.1, 0.015, 0.03), "steel", (0, 0, s * 0.3))   # klepeto
    cyl((0.49, 0, -0.04), 0.012, 0.04, "blue", 6)
def lamp():
    pipe((0, 0, 0), (0, 0, -0.75), 0.008, "dark")
    cone((0, 0, -0.82), 0.04, 0.2, 0.16, "green", 10)
    ico((0, 0, -0.9), (0.05, 0.05, 0.06), "white", 1)

def receiver():
    jag(box((0, 0, 0.08), (2.6, 2.3, 0.16), "rust"), 0.01, 21)                     # plošina
    for k in range(12): box((-1.2 + k * 0.22, 0, 0.165), (0.03, 2.2, 0.01), "dark")   # mřížka
    for y in (-1.16, 1.16): stripes_y(y)
    for k in range(10): box((1.31, -1.08 + k * 0.24, 0.17), (0.04, 0.12, 0.03), "orange" if k % 2 else "dark")
    TX, TR = -0.45, 0.7
    cyl((TX, 0, 1.3), TR, 2.1, "steel", 20)                                         # násypka (válec)
    for k in range(9): box((TX + TR * math.cos(rad(-60 + k * 15)), TR * math.sin(rad(-60 + k * 15)), R.uniform(0.5, 1.6)), (0.01, 0.06, R.uniform(0.3, 0.7)), "rust", (0, 0, rad(-60 + k * 15)))   # rezavé stružky
    for z in (0.45, 1.3, 2.15): cyl((TX, 0, z), TR + 0.03, 0.08, "rust", 20)
    for z in (0.45, 1.3, 2.15):
        for k in range(16): a = k / 16 * 2 * math.pi; cyl((TX + math.cos(a) * (TR + 0.05), math.sin(a) * (TR + 0.05), z), 0.018, 0.02, "dark", 6, (0, rad(90), a))
    a = rad(45); px, py = TX + TR * math.cos(a), TR * math.sin(a)
    box((px, py, 1.6), (0.06, 0.26, 0.9), "dark", (0, 0, a)); box((px + 0.03 * math.cos(a), py + 0.03 * math.sin(a), 1.35), (0.02, 0.18, 0.4), "sand", (0, 0, a))   # průzor s prachem
    a = rad(-45); cyl((TX + (TR + 0.03) * math.cos(a), (TR + 0.03) * math.sin(a), 1.95), 0.14, 0.05, "white", 16, (0, rad(90), a))   # manometr
    box((TX + (TR + 0.06) * math.cos(a), (TR + 0.06) * math.sin(a), 1.98), (0.01, 0.02, 0.11), "blood", (rad(35), 0, a))
    cone((TX, 0, 2.55), TR, 0.3, 0.5, "steel", 20)                                  # víko
    cyl((TX, 0, 4.6), 0.3, 3.6, "steel", 16)                                        # trubka ke stropu
    for z in (3.0, 4.0, 5.3, 6.2): cyl((TX, 0, z), 0.34, 0.1, "rust", 16)
    pipe((-0.2, -0.45, 2.3), (-0.2, -0.45, 6.4), 0.06, "dark"); pipe((-0.7, 0.45, 2.3), (-0.7, 0.45, 6.4), 0.05, "rust")
    MX = 0.3
    cyl((MX, 0, 1.15), 0.62, 0.14, "dark", 24, Y90)                                 # sání: tma
    bpy.ops.mesh.primitive_torus_add(major_radius=0.72, minor_radius=0.13, major_segments=24, minor_segments=8, location=(MX + 0.08, 0, 1.15), rotation=Y90); paint(bpy.context.object, "orange")
    for k in range(7): box((MX + 0.1, 0, 0.79 + 0.12 * k), (0.02, 1.1 - abs(k - 3) * 0.17, 0.035), "steel", (rad(R.uniform(-9, 9)), 0, 0))   # ohnutá mříž
    for k in range(10):                                                             # zuby z plechu dovnitř
        a = k / 10 * 2 * math.pi; cone((MX + 0.06, math.cos(a) * 0.5, 1.15 + math.sin(a) * 0.5), 0.05, 0.0, 0.22, "steel", 4, (math.atan2(math.cos(a), -math.sin(a)), 0, 0))
    for k in range(6): a = R.uniform(0, 2 * math.pi); box((MX + 0.2, math.cos(a) * 0.75, 1.15 + math.sin(a) * 0.75), (0.004, 0.05, 0.14), "blood", (a, 0, 0))   # otisky na prstenci
    box((0.62, 0, 0.42), (0.6, 1.2, 0.08), "orange", (0, rad(-14), 0)); box((0.92, 0, 0.32), (0.06, 1.2, 0.18), "rust")   # žlab
    bpy.ops.mesh.primitive_torus_add(major_radius=0.18, minor_radius=0.025, location=(0.0, 0.78, 0.7), rotation=(0, 0, 0)); paint(bpy.context.object, "blood")   # ventilové kolo
    pipe((0.0, 0.78, 0.7), (0.0, 0.78, 0.2), 0.03, "dark")
    box((0.15, -0.85, 0.75), (0.01, 0.3, 0.26), "orange"); box((0.16, -0.85, 0.75), (0.01, 0.05, 0.16), "dark")   # výstražná cedule
    box((TX, 0, 2.86), (0.2, 0.2, 0.12), "dark"); ico((TX, 0, 2.97), (0.08, 0.08, 0.08), "blood", 1)   # výstražná lampa (svítí hra)

def stripes_y(y):
    for k in range(16): box((-1.2 + k * 0.16, y, 0.17), (0.08, 0.04, 0.03), "orange" if k % 2 else "dark")

if __name__ == "__main__":
    for nm, fn, res in (("Shop_Tools", tools, 512), ("Shop_Upgrade", upgrade, 512), ("Shop_ArmA", arm_a, 64), ("Shop_ArmB", arm_b, 64), ("Shop_Lamp", lamp, 64), ("Receiver", receiver, 512)):
        if os.environ.get("SHOP_ONLY") and nm not in os.environ["SHOP_ONLY"].split(","): continue
        reset(); fn(); bake_export(nm, res)
