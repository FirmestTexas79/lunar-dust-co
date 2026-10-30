# Blender: výzdoba základny ve stylu Moon Sweepers (bílá, oranžová, šedá; paletové UV jako make_models_v3_blender.py).
#   SM_Deposit    PŘIJÍMAČ PRACHU: tmavá plošina, velký oranžový prstenec s mřížkou (sání), bílá skříň, trubka nahoru ke stropu
#                 (napojí se na ni žlab ze stropu), terminál vpravo s obrazovkou; tlačítko PRODAT dává hra (komponenta kvůli E).
#                 Kouká k +X, origin na zemi uprostřed plošiny.
#   SM_HoloTable  stolek uprostřed haly (bílý, oranžový pruh, tmavá deska, projektor); SM_HoloGlobe = drátěná koule (průměr 1,8 m, střed v originu)
#   SM_Locker     trojitá skříňka s oranžovými rámy (2,4 x 0,6 x 2,0 m), kouká k +X; SM_Vent = větrací mřížka na zeď (kouká k +X)
# Spuštění: blender -b --python make_deco_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
Y90 = (0, rad(90), 0)
X90 = (rad(90), 0, 0)

def torus(loc, R, r, col, rot=(0, 0, 0), seg=28, mseg=8):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=seg, minor_segments=mseg, location=loc, rotation=rot)
    return paint(bpy.context.object, col)

# ---------- depozit ----------
reset()
box((0, 0, 0.08), (2.6, 2.3, 0.16), "dark")                       # plošina
for y in (-1.16, 1.16): box((0, y, 0.17), (2.6, 0.04, 0.03), "orange")
box((1.31, 0, 0.17), (0.04, 2.3, 0.03), "orange")
box((-0.45, 0, 1.25), (1.0, 1.9, 2.2), "white")                   # skříň za prstencem
box((-0.45, 0, 1.6), (1.02, 1.92, 0.12), "orange")                # pruh
box((-0.45, 0, 2.38), (0.9, 1.7, 0.16), "grey")                   # víko
box((0.06, 0.62, 1.95), (0.02, 0.5, 0.25), "grey")                # větrací mřížka na čele skříně
for k in range(4): box((0.075, 0.62, 1.86 + 0.06 * k), (0.02, 0.46, 0.02), "dark")
cyl((0.12, 0, 1.15), 0.62, 0.12, "dark", 28, Y90)                 # mřížka v sání
for k in range(7): box((0.19, 0, 0.79 + 0.12 * k), (0.02, 1.1 - abs(k - 3) * 0.17, 0.035), "grey")
torus((0.22, 0, 1.15), 0.72, 0.13, "orange", Y90)                 # velký prstenec
torus((0.32, 0, 1.15), 0.72, 0.04, "white", Y90, 28, 6)           # bílý lem
box((0.62, 0, 0.42), (0.6, 1.2, 0.08), "orange", (0, rad(-14), 0)) # žlab pod sáním
box((0.92, 0, 0.32), (0.06, 1.2, 0.18), "orange")
cyl((-0.45, 0, 2.6), 0.42, 0.3, "white", 24)                      # hrdlo a trubka ke stropu (strop haly 6,4 m)
cyl((-0.45, 0, 4.4), 0.3, 3.6, "white", 20)
for z in (2.95, 4.0, 5.3, 6.2): cyl((-0.45, 0, z), 0.34, 0.1, "orange", 20)
box((0.55, 1.0, 0.65), (0.55, 0.55, 1.0), "white")               # terminál vpravo z pohledu hráče (Blender +y = Unreal -Y)
box((0.55, 1.0, 1.2), (0.6, 0.6, 0.1), "orange")
box((0.83, 1.0, 0.95), (0.02, 0.42, 0.3), "dark")                # obrazovka (text dává hra)
box((0.84, 1.0, 0.95), (0.01, 0.38, 0.26), "blue")
cyl((0.83, 1.0, 0.55), 0.13, 0.04, "dark", 20, Y90)              # objímka tlačítka (tlačítko je komponenta ve hře)
export("SM_Deposit")

# ---------- holo stolek ----------
reset()
cyl((0, 0, 0.42), 0.9, 0.84, "white", 8)                          # osmiboký pult
cyl((0, 0, 0.62), 0.92, 0.07, "orange", 8)
cyl((0, 0, 0.88), 0.95, 0.08, "grey", 8)
cyl((0, 0, 0.93), 0.8, 0.03, "dark", 8)                           # tmavá deska
cyl((0, 0, 1.0), 0.18, 0.14, "grey", 16)                          # projektor
cyl((0, 0, 1.08), 0.1, 0.04, "blue", 16)
box((0.86, 0, 0.62), (0.08, 0.7, 0.3), "dark")                    # obrazovka na čele
box((0.9, 0, 0.62), (0.01, 0.6, 0.22), "blue")
export("SM_HoloTable")

# ---------- drátěná koule (svítí, materiál M_HoloGlobe) ----------
reset()
bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.9, location=(0, 0, 0))
g = bpy.context.object
m = g.modifiers.new("Wire", 'WIREFRAME'); m.thickness = 0.018; m.use_relative_offset = False; m.use_even_offset = True
bpy.ops.object.modifier_apply(modifier="Wire")
paint(g, "blue")
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=0.22, location=(0, 0, 0))   # jádro: malý Měsíc uvnitř
paint(bpy.context.object, "blue")
for a in (0, 60, 120):                                             # tři prstence kolem jádra
    torus((0, 0, 0), 0.4, 0.008, "blue", (rad(a), rad(35), 0), 32, 4)
export("SM_HoloGlobe")

# ---------- skříňky ----------
reset()
box((0, 0, 1.0), (0.6, 2.4, 2.0), "grey")
for k in range(3):
    y = -0.78 + 0.78 * k
    box((0.31, y, 1.0), (0.04, 0.74, 1.9), "white")               # dvířka
    for (dy, dz, sy, sz) in ((0, 0.93, 0.74, 0.04), (0, -0.93, 0.74, 0.04), (0.35, 0, 0.04, 1.9), (-0.35, 0, 0.04, 1.9)):
        box((0.335, y + dy, 1.0 + dz), (0.02, sy, sz), "orange")   # oranžový rám
    box((0.345, y + 0.22, 1.15), (0.02, 0.05, 0.18), "dark")      # klika
    for j in range(4): box((0.335, y, 0.28 + 0.06 * j), (0.01, 0.36, 0.025), "dark") # větrání dole
    box((0.335, y, 1.55), (0.01, 0.2, 0.06), "dark")               # štítek
box((0, 0, 2.03), (0.64, 2.44, 0.06), "orange")
export("SM_Locker")

reset()
box((0, 0, 0), (0.06, 0.9, 0.45), "grey")
for j in range(5): box((0.035, 0, -0.16 + 0.08 * j), (0.02, 0.8, 0.035), "dark")
export("SM_Vent")
