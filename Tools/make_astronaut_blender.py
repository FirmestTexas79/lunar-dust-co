# Blender: SM_Astronaut = tělo hráče (třetí osoba V, stín, trailer) ve stylu Queen's Domain: jeden souvislý skafandr (boty, nohy,
# pánev, harmonikový pas, tvrdý hrudník, ramenní ložiska, rukavice, PLSS batoh s lahvemi, hadice, helma se zlatým hledím a lampou),
# zapečený malovaný stín (Tools/paint_bake.py) do T_Astronaut.png 512×512. Starý model z kvádrů měl tělo nad nohama bez pasu.
# ico(loc, size) = poloměry, rbox/box = celé rozměry. Metry, origin na zemi mezi chodidly, obličej k +X, vršek helmy 2,05 m (ve hře měřítko 0,85 = 1,74 m, viz MyProjectCharacter).
# Spuštění: LUNAR_OUT=<složka> python3 make_astronaut_blender.py ; LUNAR_PREVIEW=<png> = jen náhled ze tří stran.
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))

K = 2.05 / 1.95   # návrh v 1,95 m, výsledek 2,05 m

def S(p): return tuple(c * K for c in p)

# díly pro chůzi (SM_Astro_<díl>, origin v kloubu): trup, stehna (kyčel), holeně s botou (koleno), paže (rameno).
# L = +Y v Blenderu. Klouby v metrech (před K): kyčel (0, ±0.105, 0.92), koleno (0.03, ±0.11, 0.5), rameno (0, ±0.285, 1.47).
MARKS = []
def mark(g): MARKS.append((len(P), g))
PIVOT = {"Torso": (0, 0, 0), "ThighL": (0, 0.105, 0.92), "ThighR": (0, -0.105, 0.92), "ShinL": (0.03, 0.11, 0.5), "ShinR": (0.03, -0.11, 0.5),
         "ArmL": (0, 0.285, 1.47), "ArmR": (0, -0.285, 1.47)}
GROUPS = list(PIVOT)

def tag(n0):
    """Každému objektu od indexu n0 zapíše do ploch atribut part (index do GROUPS) podle značek mark()."""
    m = sorted(MARKS)
    for i, o in enumerate(P[n0:], n0):
        g = "Torso"
        for at, gg in m:
            if at <= i: g = gg
        a = o.data.attributes.get("part") or o.data.attributes.new("part", 'INT', 'FACE')
        for k in range(len(o.data.polygons)): a.data[k].value = GROUPS.index(g)

def astronaut(name, ox=0.0):
    W, O, G, D = "white", "orange", "grey", "dark"
    n0 = len(P); MARKS.clear()
    for s in (-1, 1):
        y = s * 0.11
        mark("ShinL" if s > 0 else "ShinR")
        rbox(S((0.05, y, 0.075)), S((0.31, 0.15, 0.15)), G, 0.3, 2)                     # bota
        box(S((0.06, y, 0.014)), S((0.33, 0.16, 0.028)), D)                              # podrážka
        cyl(S((0.0, y, 0.165)), 0.098 * K, 0.04 * K, O, 10)                              # manžeta boty
        seg(S((0.0, y, 0.15)), S((0.03, y, 0.5)), 0.088 * K, 0.098 * K, W, 0.95, 8)       # holeň
        rbox(S((0.105, y, 0.5)), S((0.08, 0.13, 0.13)), G, 0.3, 2)                       # chránič kolena
        mark("ThighL" if s > 0 else "ThighR")
        seg(S((0.03, y, 0.5)), S((0.0, y * 0.95, 0.92)), 0.098 * K, 0.125 * K, W, 0.95, 8) # stehno
        box(S((0.0, y * 1.75, 0.72)), S((0.12, 0.03, 0.16)), G)                          # kapsa na stehně
    mark("Torso")
    seg(S((0.0, 0, 0.82)), S((0.0, 0, 1.0)), 0.2 * K, 0.205 * K, W, 0.78, 8)              # pánev (spojuje nohy s trupem)
    seg(S((0.0, 0, 0.97)), S((0.0, 0, 1.14)), 0.185 * K, 0.19 * K, W, 0.8, 8)             # pas
    for z in (0.99, 1.04, 1.09):                                                         # harmonika pasu
        cyl(S((0.0, 0, z)), 0.2 * K, 0.026 * K, G, 12)
    cyl(S((0.0, 0, 0.84)), 0.215 * K, 0.05 * K, D, 12)                                   # opasek
    rbox(S((0.0, 0, 1.33)), S((0.36, 0.52, 0.46)), W, 0.28, 2)                           # tvrdý hrudník
    box(S((0.2, 0, 1.24)), S((0.08, 0.27, 0.14)), G)                                     # ovládací panel na hrudi
    for k in range(3): box(S((0.245, -0.08 + 0.08 * k, 1.25)), S((0.02, 0.045, 0.04)), O if k == 1 else D)
    box(S((0.185, -0.14, 1.44)), S((0.01, 0.13, 0.06)), O)                               # firemní nášivka
    box(S((0.185, 0.14, 1.44)), S((0.01, 0.1, 0.05)), D)                                 # jmenovka
    cyl(S((0.01, 0, 1.575)), 0.175 * K, 0.06 * K, O, 14)                                  # krční prstenec
    for s in (-1, 1):
        mark("ArmL" if s > 0 else "ArmR")
        sh = S((0.0, s * 0.285, 1.47)); el = S((0.04, s * 0.33, 1.18)); wr = S((0.13, s * 0.31, 0.98))
        ico(sh, S((0.085, 0.085, 0.085)), W, 1)                                             # rameno
        cyl(S((0.0, s * 0.3, 1.45)), 0.082 * K, 0.035 * K, O, 10, (rad(90), 0, 0))       # ramenní ložisko
        seg(sh, el, 0.078 * K, 0.07 * K, W, 0.95, 8)                                     # nadloktí
        cyl(S((0.02, s * 0.315, 1.3)), 0.08 * K, 0.04 * K, O, 10)                        # páska na rukávu
        ico(el, S((0.052, 0.052, 0.052)), G, 1)                                             # loket
        seg(el, wr, 0.07 * K, 0.058 * K, W, 0.95, 8)                                     # předloktí
        cyl(wr, 0.064 * K, 0.035 * K, O, 10)                                             # zápěstní prstenec
        rbox(S((0.155, s * 0.31, 0.9)), S((0.11, 0.075, 0.14)), D, 0.35, 2)              # rukavice
        rbox(S((0.185, s * 0.275, 0.92)), S((0.04, 0.035, 0.07)), D, 0.35, 2)            # palec
    mark("Torso")
    ico(S((0.02, 0, 1.8)), S((0.21, 0.2, 0.21)), W, 2)                                 # helma
    ico(S((0.085, 0, 1.795)), S((0.17, 0.165, 0.14)), O, 2)                              # zlaté hledí
    box(S((0.03, 0.17, 1.93)), S((0.1, 0.04, 0.05)), G); cyl(S((0.085, 0.17, 1.93)), 0.025 * K, 0.02 * K, "white", 8, (0, rad(90), 0))  # lampa
    rbox(S((-0.28, 0, 1.32)), S((0.24, 0.48, 0.6)), W, 0.2, 2)                           # batoh PLSS
    box(S((-0.3, 0, 1.64)), S((0.2, 0.42, 0.06)), G)                                     # víko batohu
    for s in (-1, 1): cyl(S((-0.42, s * 0.12, 1.28)), 0.065 * K, 0.46 * K, G, 10)       # lahve
    box(S((-0.405, 0, 1.12)), S((0.03, 0.2, 0.06)), D)                                   # mřížka chlazení
    cyl(S((-0.34, 0.17, 1.85)), 0.008 * K, 0.42 * K, D, 5)                               # anténa
    pipe(S((-0.16, 0.2, 1.12)), S((0.05, 0.25, 1.06)), 0.028 * K, G)                     # hadice z batohu
    pipe(S((0.05, 0.25, 1.06)), S((0.2, 0.12, 1.18)), 0.028 * K, G)                      # ... k panelu
    tag(n0)

def split(o):
    """Rozdělí upečeného astronauta na díly podle atributu part; origin dílu = kloub, export SM_Astro_<díl>.fbx (sdílí T_Astronaut)."""
    import bmesh
    out = []
    for gi, g in enumerate(GROUPS):
        c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c)
        bm = bmesh.new(); bm.from_mesh(c.data)
        lay = bm.faces.layers.int.get("part")
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[lay] != gi], context='FACES')
        pv = Vector(S(PIVOT[g]))
        for v in bm.verts: v.co -= pv
        bm.to_mesh(c.data); bm.free(); c.name = "SM_Astro_" + g
        out.append(c)
    return out

def broom(name, ox=0.0):
    """SM_Tool_Broom (pro trailer): úchop v originu, násada dolů (-Z) 1,3 m, oranžová hlava se štětinami, pás na násadě."""
    seg((0, 0, 0.12), (0, 0, -1.25), 0.018, 0.018, "white", 0.95, 6)
    cyl((0, 0, 0.04), 0.024, 0.16, "dark", 8)
    cyl((0, 0, -0.55), 0.021, 0.07, "orange", 8)
    rbox((0, 0, -1.29), (0.1, 0.46, 0.08), "orange", 0.25, 2)
    box((0, 0, -1.37), (0.08, 0.44, 0.09), "dark")

person = astronaut
CREW["Astro"] = dict(h=2.05)
CREW["Broom"] = dict(h=1.8)

def bake_astro():
    reset(); o, img = baked("Astro", 0.0, 512); o.name = "SM_Astronaut"; return o, img

PREV = os.environ.get("LUNAR_PREVIEW")
if PREV:
    o, img = bake_astro(); show_tex(o, img)
    sc = bpy.context.scene
    for i, a in enumerate((0, 140, 230)):
        if i:
            c = o.copy(); c.data = o.data; sc.collection.objects.link(c); c.location.y = i * 1.1; c.rotation_euler.z = rad(a)
    o.location.y = 0
    sc.render.resolution_x, sc.render.resolution_y = 960, 640
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (4.6, 1.1, 1.3); cam.rotation_euler = (Vector((0, 1.1, 1.05)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 38
    for e, rot in ((2.5, (rad(55), 0, rad(20))), (0.6, (rad(70), 0, rad(160)))):
        l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = e; l.rotation_euler = rot; sc.collection.objects.link(l)
    if not sc.world: sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    o, img = bake_astro()
    img.filepath_raw = os.path.join(OUT, "T_Astronaut.png"); img.file_format = 'PNG'; img.save()
    show_tex(o, img)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_Astronaut.fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", o.name, len(o.data.polygons))
    for c in split(o):
        bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.context.view_layer.objects.active = c
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, c.name + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
        print("MODEL_OK", c.name, len(c.data.polygons))
    globals()["person"] = broom; reset(); b, bimg = baked("Broom", 0.0, 128); b.name = "SM_Tool_Broom"
    bimg.filepath_raw = os.path.join(OUT, "T_Tool_Broom.png"); bimg.file_format = 'PNG'; bimg.save(); show_tex(b, bimg)
    bpy.ops.object.select_all(action='DESELECT'); b.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_Tool_Broom.fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", b.name, len(b.data.polygons))
