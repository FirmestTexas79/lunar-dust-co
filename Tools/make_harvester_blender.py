# Blender: druhé vozidlo THE LAST SWEEP – těžký pásový sběrač TS-9 „Krtek“ (asi 5,6 x 3,4 x 3,3 m, jede k +X, origin na zemi uprostřed).
#   SM_Harvester       podvozek na dvou pásech (kladky, články pásu), kabina s okny a rámy, střešní rampa se světly a majáky,
#                      zásobník vzadu s žebry a žebříkem, výfuky, sací potrubí, ramena s hydraulikou, kryt válce s výstražnými pruhy
#   SM_Harvester_Drum  rotační kartáčový válec (osa Y, origin = střed válce), hra ho točí; v modelu vozidla je jeho místo (2,75; 0; 0,45)
# Paleta a pomocné funkce jako make_models_v3_blender.py (materiál M_Palette); hrany kvádrů mají malé zkosení.
# Spuštění: LUNAR_OUT=<složka> [LUNAR_SHOTS=<složka náhledů>] python3 make_harvester_blender.py  (pip bpy) nebo blender -b --python ...
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
X90 = (rad(90), 0, 0)   # válec s osou Y
Y90 = (0, rad(90), 0)   # válec s osou X
SHOTS = os.environ.get("LUNAR_SHOTS", "")

def bev(o, w=0.025):
    """Zkosí hrany (po aplikaci měřítka), ať hrany chytají světlo."""
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    m = o.modifiers.new("b", 'BEVEL'); m.width = w; m.segments = 1; m.limit_method = 'ANGLE'
    bpy.ops.object.modifier_apply(modifier="b")
    for p in o.data.polygons: p.use_smooth = False
    return o

def bx(loc, size, col, rot=(0, 0, 0), w=0.025):
    return bev(box(loc, size, col, rot), min(w, min(size) * 0.3))

# ---------- tělo ----------
reset()
L, TY = 4.6, 1.35                                                   # délka pásu, střed pásu v Y
for s in (-1, 1):
    y = s * TY
    bx((0, y, 0.48), (L - 0.9, 0.72, 0.9), "dark")                  # pás (střed)
    for x in (-(L - 0.9) / 2, (L - 0.9) / 2):
        cyl((x, y, 0.48), 0.45, 0.72, "dark", 16, X90)              # zaoblené konce pásu
        cyl((x, y + s * 0.37, 0.48), 0.2, 0.04, "grey", 12, X90)    # hnací kolo
        cyl((x, y + s * 0.39, 0.48), 0.08, 0.04, "orange", 8, X90)
    for k in range(5):
        x = -1.4 + k * 0.7
        cyl((x, y + s * 0.37, 0.3), 0.17, 0.04, "grey", 12, X90)    # kladky
        cyl((x, y + s * 0.39, 0.3), 0.06, 0.03, "dark", 8, X90)
    for k in range(15):                                             # články pásu nahoře a dole
        x = -(L - 0.9) / 2 + k * (L - 0.9) / 14
        bx((x, y, 0.95), (0.1, 0.76, 0.05), "grey", w=0.01)
        bx((x, y, 0.01), (0.1, 0.76, 0.04), "grey", w=0.01)
    bx((0, y, 1.0), (L - 0.4, 0.82, 0.08), "orange")                # blatník nad pásem
    bx((0, y + s * 0.42, 1.0), (L - 0.4, 0.02, 0.12), "dark", w=0.005)
bx((0, 0, 1.15), (4.3, 2.0, 0.55), "grey")                          # rám
bx((0, 0, 0.9), (3.8, 1.9, 0.3), "dark")                            # podvozek
for s in (-1, 1):
    for k in range(4): bx((1.5 - k * 1.0, s * 1.0, 1.15), (0.5, 0.03, 0.08), "dark", w=0.005) # větrací štěrbiny v rámu

# kabina vpředu
bx((1.15, 0, 2.05), (1.45, 1.95, 1.3), "white")
bx((1.88, 0, 2.15), (0.03, 1.7, 0.75), "blue", w=0.005)             # čelní sklo
for y in (-0.57, 0, 0.57): bx((1.9, y, 2.15), (0.04, 0.06, 0.82), "dark", w=0.005)  # rámy skla
bx((1.9, 0, 2.55), (0.05, 1.8, 0.06), "dark", w=0.005)
bx((1.9, 0, 1.76), (0.05, 1.8, 0.06), "dark", w=0.005)
for s in (-1, 1):
    bx((1.2, s * 0.985, 2.18), (1.1, 0.03, 0.7), "blue", w=0.005)   # boční okna
    bx((1.2, s * 1.0, 2.18), (0.05, 0.04, 0.74), "dark", w=0.005)
    bx((0.72, s * 1.0, 1.85), (0.06, 0.04, 0.9), "dark", w=0.005)   # dveře (spára)
    bx((0.85, s * 1.02, 1.95), (0.14, 0.03, 0.04), "grey", w=0.005) # klika
    pipe((1.85, s * 1.0, 2.5), (2.05, s * 1.3, 2.45), 0.025, "dark") # zrcátko
    bx((2.07, s * 1.32, 2.4), (0.04, 0.2, 0.28), "dark", w=0.01)
bx((1.15, 0, 2.74), (1.55, 2.05, 0.1), "orange")                    # střecha
bx((1.55, 0, 2.86), (0.25, 1.9, 0.14), "dark")                      # světelná rampa
for y in (-0.7, -0.25, 0.25, 0.7): bx((1.68, y, 2.86), (0.03, 0.3, 0.09), "white", w=0.005)
for y in (-0.92, 0.92): cyl((1.55, y, 3.0), 0.09, 0.14, "orange", 12)   # majáky
for y in (-0.6, -0.35, 0.35, 0.6): bx((1.92, y, 1.58), (0.05, 0.2, 0.12), "white", w=0.01)  # světla dole na kabině
bx((1.92, 0, 1.58), (0.05, 0.36, 0.12), "dark", w=0.01)             # mřížka
pipe((0.5, 0.85, 2.79), (0.5, 0.85, 3.55), 0.012, "grey")           # anténa

# zásobník vzadu
bx((-1.0, 0, 2.2), (2.3, 2.15, 1.55), "white")
for z in (1.65, 2.2, 2.75): bx((-1.0, 0, z), (2.34, 2.19, 0.07), "orange", w=0.01)   # žebra
bx((-1.0, 0, 3.0), (2.0, 1.8, 0.08), "grey")                        # víko
bx((-1.0, 0.45, 3.06), (0.7, 0.6, 0.06), "dark")                    # průlez
bx((-2.17, 0, 2.0), (0.04, 1.5, 0.9), "dark")                       # výsypná dvířka
for y in (-0.5, 0.5): pipe((-2.2, y, 2.45), (-2.2, y, 1.55), 0.03, "grey")  # panty
for s in (-1, 1): bx((-2.18, s * 0.95, 1.55), (0.05, 0.16, 0.1), "orange", w=0.01)  # zadní světla
for y in (0.85, 1.0):                                               # žebřík
    pipe((-2.22, y, 1.2), (-2.22, y, 3.0), 0.02, "grey")
for k in range(7): pipe((-2.22, 0.85, 1.35 + k * 0.25), (-2.22, 1.0, 1.35 + k * 0.25), 0.015, "grey")
for s in (-1, 1):                                                   # výfuky
    pipe((-0.1, s * 1.0, 1.4), (-0.1, s * 1.0, 3.2), 0.07, "dark")
    cyl((-0.1, s * 1.0, 3.24), 0.09, 0.08, "grey", 10)
pts = [(2.6, 1.25, 0.85), (2.2, 1.18, 1.35), (1.95, 1.17, 2.9), (0.3, 1.17, 3.15), (-0.3, 0.9, 3.15)]   # sací potrubí po pravém boku do zásobníku
for a, b in zip(pts, pts[1:]): pipe(a, b, 0.15, "grey", 12)
for q in pts[1:-1]: ico(q, (0.15, 0.15, 0.15), "grey", 1)            # kolena
for x in (2.1, 1.0): bx((x, 1.09, 2.9 if x > 1.5 else 3.0), (0.08, 0.1, 0.24), "dark", w=0.01)   # objímky

# kryt válce vpředu a ramena
bx((2.75, 0, 0.62), (0.95, 3.4, 0.45), "orange")                    # kryt nad válcem
bx((2.75, 0, 0.42), (1.0, 3.45, 0.06), "dark")
for s in (-1, 1):
    bx((2.75, s * 1.7, 0.42), (1.0, 0.08, 0.75), "orange")          # bočnice
    limb((1.9, s * 0.8, 1.05), (2.55, s * 1.2, 0.75), 0.14, "grey") # rameno
    pipe((1.6, s * 0.6, 1.4), (2.45, s * 1.0, 0.85), 0.05, "dark")  # hydraulika
    pipe((1.95, s * 0.75, 1.15), (2.45, s * 1.0, 0.85), 0.03, "white")
for k in range(9):                                                  # výstražné pruhy na krytu
    bx((3.23, -1.45 + k * 0.36, 0.62), (0.03, 0.16, 0.36), "dark", (rad(35), 0, 0), w=0.005)
for y in (-1.2, 1.2): bx((3.24, y, 0.88), (0.05, 0.22, 0.1), "white", w=0.01)       # světla na krytu
export("SM_Harvester")

# ---------- rotační válec (osa Y, origin uprostřed) ----------
reset()
cyl((0, 0, 0), 0.2, 3.2, "dark", 16, X90)                            # jádro
for k in range(17):
    cyl((0, -1.52 + k * 0.19, 0), 0.4, 0.08, "orange" if k % 2 else "dark", 16, X90)   # kroužky štětin
for a in range(0, 360, 45):                                          # podélné lišty, ať je vidět, že se točí
    r = rad(a)
    bx((0.36 * math.cos(r), 0, 0.36 * math.sin(r)), (0.07, 3.15, 0.07), "white", (0, -r, 0), w=0.01)
export("SM_Harvester_Drum")

if SHOTS:
    import mathutils
    os.makedirs(SHOTS, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for n in ("SM_Harvester", "SM_Harvester_Drum"): bpy.ops.import_scene.fbx(filepath=os.path.join(OUT, n + ".fbx"))
    drum = bpy.data.objects["SM_Harvester_Drum"]; drum.location = (2.75, 0, 0.45)
    img = bpy.data.images.new("pal", 2, 3)
    cols = {"grey": (0.42, 0.45, 0.52), "dark": (0.06, 0.065, 0.08), "white": (0.82, 0.83, 0.86), "orange": (1.0, 0.38, 0.04), "blue": (0.12, 0.35, 0.7), "sand": (0.8, 0.7, 0.5)}
    px = [0.0] * (2 * 3 * 4)
    for name, (u, v) in CELL.items():
        i = int(u * 2); j = int(v * 3); c = cols[name]; k = (j * 2 + i) * 4; px[k:k + 4] = [c[0], c[1], c[2], 1]
    img.pixels = px
    m = bpy.data.materials.new("palprev"); m.use_nodes = True; nt = m.node_tree
    t = nt.nodes.new("ShaderNodeTexImage"); t.image = img; t.interpolation = 'Closest'
    b = nt.nodes["Principled BSDF"]; nt.links.new(t.outputs[0], b.inputs["Base Color"]); b.inputs["Roughness"].default_value = 0.5
    for o in bpy.data.objects:
        if o.type == 'MESH': o.data.materials.clear(); o.data.materials.append(m)
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 24; sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.07, 1)
    for nm, en, rot in (("s", 3.0, (0.8, 0.3, 0.9)), ("f", 1.0, (1.1, 0, 3.6))):
        l = bpy.data.lights.new(nm, "SUN"); l.energy = en; lo = bpy.data.objects.new(nm, l); sc.collection.objects.link(lo); lo.rotation_euler = rot
    bpy.ops.mesh.primitive_plane_add(size=60); g = bpy.context.object
    gm = bpy.data.materials.new("g"); gm.use_nodes = True; gm.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (0.3, 0.29, 0.28, 1); g.data.materials.append(gm)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.lens = 35
    sc.render.resolution_x, sc.render.resolution_y = 1200, 800
    for nm, pos in (("harv_front", (9, -6, 3.2)), ("harv_back", (-8, 6, 4.0))):
        cam.location = pos; cam.rotation_euler = (mathutils.Vector((0.3, 0, 1.4)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = os.path.join(SHOTS, nm + ".png"); bpy.ops.render.render(write_still=True); print("SHOT_OK", nm)
