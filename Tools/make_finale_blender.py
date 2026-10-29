# Blender: modely pro konec hry (Lunar Dust Co.). Low poly ve stylu PS1. 1 jednotka = 1 m, +X = dopředu v Unrealu, Unreal Y = -Blender y.
# Barvy dává hra (LunarVisual::Tint), proto je každá barva zvlášť jako jeden mesh; pomocné funkce a palety z make_models_v3_blender.py.
#   SM_Fin_Pedestal  podstavec zlatého tlačítka (paleta), deska nahoře nakloněná k +X, origin na zemi
#   SM_Fin_Button    zlaté tlačítko (origin = střed spodku), SM_Fin_Crater = val kráteru po dopadu (paleta, střed kráteru)
#   SM_Roadster_*    sportovní kabriolet 3,95 x 1,85 m, předek k +X: Body (lak), Trim (pneu, sedačky, mřížka), Chrome (disky, zrcátka),
#                    Shield (rám čelního skla), DoorL = levé dveře (Unreal -Y), origin v předním pantu
#   SM_Puppet_*      postava 1,9 m s velkou hlavou, kouká k +X: Shirt (černá + boty), Pants, Skin (krk, předloktí, ruce),
#                    Head (origin v krku, kolem něj se kývá), Hair a Eyes (stejný origin jako Head), Mouth (origin ve středu pusy)
# Spuštění: blender -b --python make_finale_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import os, math, random, bmesh, bpy
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
X90 = (rad(90), 0, 0)   # válec s osou podél y (kola)
Y90 = (0, rad(90), 0)   # válec s osou podél x
rnd = random.Random(7)

def mesh_obj(verts, faces, col, name="m"):
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); me.update()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.context.view_layer.objects.active = o
    return paint(o, col)

def loft(sections, col, y_off=0.0):
    """Trup z příčných řezů (x, půlšířka, spodek, vršek): osmiúhelník na řez, konce zavřené."""
    V, F = [], []
    for x, hw, z0, z1 in sections:
        ring = [(hw * 0.78, z1), (hw, z1 - 0.13), (hw, z0 + 0.12), (hw * 0.86, z0),
                (-hw * 0.86, z0), (-hw, z0 + 0.12), (-hw, z1 - 0.13), (-hw * 0.78, z1)]
        V += [(x, y + y_off, z) for y, z in ring]
    n = 8
    for s in range(len(sections) - 1):
        for k in range(n):
            a, b = s * n + k, s * n + (k + 1) % n
            F.append((a, b, b + n, a + n))
    F.append(tuple(range(n))[::-1]); F.append(tuple(range((len(sections) - 1) * n, len(sections) * n)))
    o = mesh_obj(V, F, col, "hull")
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
    return o

# ---------- podstavec: tmavý sloup s oranžovým pruhem, nakloněná deska s rámem pro skleněný kryt ----------
reset()
box((0, 0, 0.05), (0.8, 0.8, 0.1), "dark")
box((0, 0, 0.55), (0.5, 0.5, 0.9), "grey")
for z in (0.3, 0.8):
    box((0, 0, z), (0.52, 0.52, 0.06), "orange")
box((0, 0, 1.05), (0.7, 0.7, 0.12), "dark", (0, rad(-15), 0))   # deska nakloněná k hráči (+X)
box((0, 0, 1.1), (0.6, 0.6, 0.03), "white", (0, rad(-15), 0))
export("SM_Fin_Pedestal")

# ---------- zlaté tlačítko: nízký válec a kopule ----------
reset()
cyl((0, 0, 0.03), 0.17, 0.06, "orange", 16)
ico((0, 0, 0.06), (0.14, 0.14, 0.08), "orange", 2)
export("SM_Fin_Button")

# ---------- val kráteru: zubatý prstenec (vnitřek ohořelý), ve středu nic (auto stojí na povrchu planety) ----------
reset()
N = 26
def ring_mesh(r_in, r_mid, r_out, h, col):
    V, F = [], []
    for k in range(N):
        a = 2 * math.pi * k / N
        j = rnd.uniform(0.85, 1.2)
        for r, z in ((r_in, -0.15), (r_mid * rnd.uniform(0.95, 1.05), h * j), (r_out, -0.2)):
            V.append((r * math.cos(a), r * math.sin(a), z))
    for k in range(N):
        a, b = k * 3, ((k + 1) % N) * 3
        F.append((a, b, b + 1, a + 1)); F.append((a + 1, b + 1, b + 2, a + 2))
    o = mesh_obj(V, F, col, "rim")
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
    return o
ring_mesh(3.4, 4.6, 6.2, 0.75, "grey")
ring_mesh(2.6, 3.0, 3.55, 0.12, "dark")                        # ohořelý vnitřní okraj
for k in range(9):                                              # kameny na valu
    a = rnd.uniform(0, 2 * math.pi); r = rnd.uniform(4.2, 5.6)
    ico((r * math.cos(a), r * math.sin(a), 0.4), (rnd.uniform(0.2, 0.45),) * 2 + (rnd.uniform(0.15, 0.3),), "grey", 1)
export("SM_Fin_Crater")

# ---------- kabriolet: lak (trup bez levých dveří) ----------
reset()
loft([(-1.97, 0.78, 0.30, 0.80), (-1.75, 0.90, 0.22, 0.93), (-1.05, 0.93, 0.20, 0.90), (-0.55, 0.92, 0.20, 0.80),
      (0.45, 0.92, 0.20, 0.80), (1.05, 0.90, 0.20, 0.73), (1.65, 0.85, 0.22, 0.60), (1.97, 0.72, 0.28, 0.46)], "orange")
box((-1.6, 0, 0.98), (0.35, 1.6, 0.05), "orange", (0, rad(-8), 0))   # malý spoiler
for y in (-0.35, 0.35):
    box((-0.95, y, 0.93), (0.75, 0.42, 0.1), "orange", (0, rad(4), 0))  # hrby za sedačkami
export("SM_Roadster_Body")

# ---------- kabriolet: tmavé díly ----------
reset()
for x in (-1.25, 1.28):
    for y in (-0.84, 0.84):
        cyl((x, y, 0.33), 0.33, 0.26, "dark", 14, X90)          # pneumatiky
for y in (-0.35, 0.35):
    box((-0.25, y, 0.62), (0.5, 0.48, 0.18), "dark")             # sedák
    box((-0.52, y, 0.95), (0.14, 0.46, 0.62), "dark", (0, rad(-12), 0))  # opěradlo
    box((-0.6, y, 1.3), (0.1, 0.28, 0.2), "dark")                # opěrka hlavy
box((0.42, 0, 0.78), (0.18, 1.6, 0.14), "dark")                  # palubní deska
cyl((0.28, 0.35, 0.9), 0.16, 0.04, "dark", 12, (0, rad(65), 0))  # volant (vlevo = Blender +y)
box((1.95, 0, 0.36), (0.06, 1.0, 0.1), "dark")                   # mřížka v nose
box((-1.96, 0, 0.36), (0.06, 1.3, 0.14), "dark")                 # difuzor
box((0, 0, 0.21), (3.3, 1.7, 0.04), "dark")                      # podlaha
export("SM_Roadster_Trim")

# ---------- kabriolet: chrom (disky, zrcátka, rám skla) ----------
reset()
for x in (-1.25, 1.28):
    for y in (-0.98, 0.98):
        cyl((x, y, 0.33), 0.2, 0.02, "grey", 10, X90)
        for k in range(5):
            a = 2 * math.pi * k / 5
            box((x + 0.1 * math.cos(a), y, 0.33 + 0.1 * math.sin(a)), (0.05, 0.03, 0.18), "grey", (0, a, 0))
for y in (-0.98, 0.98):
    box((0.55, y, 0.92), (0.14, 0.12, 0.09), "grey")
export("SM_Roadster_Chrome")
reset()
box((0.62, 0, 1.06), (0.04, 1.72, 0.06), "grey", (0, rad(-35), 0))  # horní rám čelního skla
for y in (-0.86, 0.86):
    box((0.52, y, 0.94), (0.04, 0.04, 0.34), "grey", (0, rad(-35), 0))
export("SM_Roadster_Shield")
reset()
box((0.52, 0, 0.93), (0.02, 1.68, 0.3), "blue", (0, rad(-35), 0))  # samotné sklo (hra mu dá M_LunarGlass)
export("SM_Roadster_Glass")

# ---------- kabriolet: levé dveře (Unreal -Y = Blender +y), origin v předním pantu na boku ----------
reset()
box((-0.55, 0.0, 0.0), (1.1, 0.05, 0.5), "orange")             # panel: od pantu dozadu
box((-0.75, 0.03, 0.12), (0.18, 0.02, 0.04), "grey")            # klika
box((-0.55, -0.03, 0.12), (1.0, 0.02, 0.06), "dark")            # vnitřní madlo
export("SM_Roadster_DoorL")

# ---------- loutka: černé triko a boty ----------
reset()
HS = 1.25  # hlava větší než má být (loutka)
box((0, 0, 1.25), (0.26, 0.46, 0.55), "dark")                   # trup
box((0, 0, 1.0), (0.24, 0.42, 0.06), "dark")
for y in (-0.29, 0.29):
    limb((0, y, 1.48), (0.04, y * 1.12, 1.2), 0.13, "dark")     # rukávy
    box((0.05, y * 0.4, 0.04), (0.3, 0.13, 0.08), "dark")       # boty
export("SM_Puppet_Shirt")
reset()
box((0, 0, 0.93), (0.25, 0.42, 0.14), "dark")                   # pas
for y in (-0.11, 0.11):
    limb((0, y, 0.9), (0.01, y, 0.08), 0.17, "dark")            # nohavice
export("SM_Puppet_Pants")
reset()
cyl((0, 0, 1.58), 0.07, 0.12, "white", 8)                       # krk
for y in (-0.29, 0.29):
    limb((0.04, y * 1.12, 1.2), (0.12, y * 1.15, 0.95), 0.1, "white")  # předloktí
    ico((0.13, y * 1.15, 0.9), (0.06, 0.05, 0.08), "white", 1)          # dlaně
export("SM_Puppet_Skin")
# hlava: origin v krku (z 1,62); vše na hlavě se kýve kolem něj
NECK = 1.62
reset()
box((0, 0, 0.17 * HS), (0.22 * HS, 0.2 * HS, 0.3 * HS), "white")           # lebka
box((0.02, 0, 0.04 * HS), (0.18 * HS, 0.17 * HS, 0.1 * HS), "white")       # brada
box((0.12 * HS, 0, 0.16 * HS), (0.06, 0.035, 0.08), "white", (0, rad(-20), 0))  # nos
for y in (-0.105 * HS, 0.105 * HS):
    box((0, y, 0.17 * HS), (0.05, 0.03, 0.07), "white")                    # uši
export("SM_Puppet_Head")
reset()
box((-0.01, 0, 0.33 * HS), (0.24 * HS, 0.22 * HS, 0.06 * HS), "dark")      # vlasy nahoře
box((-0.1 * HS, 0, 0.24 * HS), (0.05 * HS, 0.22 * HS, 0.2 * HS), "dark")   # vzadu
for y in (-0.105 * HS, 0.105 * HS):
    box((-0.02, y, 0.28 * HS), (0.16 * HS, 0.025, 0.08 * HS), "dark")      # po stranách
export("SM_Puppet_Hair")
reset()
for y in (-0.048 * HS, 0.048 * HS):
    ico((0.111 * HS, y, 0.21 * HS), (0.018, 0.03, 0.022), "dark", 1)       # malé černé oči
export("SM_Puppet_Eyes")
reset()
box((0, 0, 0), (0.02, 0.09 * HS, 0.022), "dark")                            # pusa (hra ji natahuje do výšky)
export("SM_Puppet_Mouth")
print("MOUTH_AT", round(0.111 * HS, 4), 0, round(0.085 * HS, 4), "NECK", NECK)
