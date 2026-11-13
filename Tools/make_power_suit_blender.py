# Blender: ENERGETIKA a SKAFANDR (PS1, zapečené textury jako vrak a posádka). Metry, +X dopředu, origin na podlaze.
#   ENERGIE (místnost v levém šestiúhelníku základny):
#     SM_Pw_RTG       radioizotopový zdroj: válec s chladicími žebry, výstražný štítek (stálých 1,2 kW)
#     SM_Pw_Battery   regál baterií se 4 články (LED pruhy stavu dodává hra), další regály přibývají s vylepšením
#     SM_Pw_Refinery  rafinérie (elektrolýza roztaveného regolitu): pec s násypkou, okénko taveniny (svítí ve hře), komín
#     SM_Pw_Reactor   reaktor na svítící prach: tlaková nádoba v kleci, průhled na jádro (jádro svítí ve hře)
#     SM_Pw_O2Tank    tři vysoké lahve kyslíku s potrubím a manometrem (další trojice s vylepšením nádrží)
#     SM_Pw_Console   pult s CRT obrazovkou a násypným tlačítkem
#     SM_Pw_Solar     solární panel na stožáru (staví se na střechu)
#   SKAFANDR (skříň v pravém šestiúhelníku, figurína se mění podle vylepšení):
#     SM_Suit_Locker  otevřená skříň se stojanem;  SM_Suit_Body  prázdný skafandr na stojanu (helma bez hledí)
#     SM_SuitUp_Tank  jedna láhev na zádech (hra jich dá 1-3), SM_SuitUp_Battery akumulátor na boku, SM_SuitUp_Boots magnetické boty,
#     SM_SuitUp_Visor hledí helmy (hra ho tóne), SM_SuitUp_Damp tlumicí polštáře na kloubech, SM_SuitUp_Armor pancéřové pláty
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
_dig = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_dig_blender.py"), encoding="utf-8").read().split("# ---------------- MAGNET")[0]
exec(compile(_dig.split("random.seed(211)")[1], "dig_helpers", "exec"))
random.seed(42)

def rtg():
    cyl((0, 0, 0.08), 0.42, 0.16, "dark", 10)
    cyl((0, 0, 0.62), 0.24, 1.0, "grey", 10)
    for k in range(8):                                                   # chladicí žebra
        a = k / 8 * 2 * math.pi
        o = box((math.cos(a) * 0.36, math.sin(a) * 0.36, 0.62), (0.26, 0.03, 0.9), "white"); o.rotation_euler = (0, 0, a)
    cyl((0, 0, 1.16), 0.3, 0.08, "dark", 10)
    box((0.25, 0, 0.9), (0.02, 0.16, 0.16), "orange"); box((0.26, 0, 0.9), (0.02, 0.06, 0.06), "dark")   # štítek radiace

def battery():
    box((0, 0, 1.0), (0.6, 1.4, 2.0), "dark")
    box((0.31, 0, 1.0), (0.02, 1.44, 2.04), "grey")
    for k in range(4):                                                   # články
        z = 0.35 + k * 0.45
        box((0.33, 0, z), (0.04, 1.2, 0.36), "grey"); box((0.36, -0.45, z), (0.02, 0.2, 0.1), "orange")
    for y in (-0.6, 0.6): pipe((0.0, y, 2.0), (0.0, y, 2.6), 0.04, "dark")

def refinery():
    box((0, 0, 0.9), (1.5, 1.6, 1.8), "grey")
    box((0.76, 0, 0.9), (0.04, 1.62, 0.14), "orange")
    box((0.76, 0, 1.6), (0.04, 1.62, 0.14), "orange")
    box((0.77, 0, 1.15), (0.03, 0.7, 0.4), "dark")                      # rám okénka (tavenina svítí ve hře)
    cone((0, 0.2, 2.25), 0.2, 0.7, 0.7, "white", 8)                     # násypka
    cyl((-0.4, -0.5, 2.6), 0.16, 1.6, "dark", 8)                        # komín
    for k in range(3): pipe((-0.75, -0.6 + k * 0.3, 0.6 + k * 0.3), (-1.1, -0.6 + k * 0.3, 0.6 + k * 0.3), 0.06, "dark")
    box((0, 0, 0.05), (1.7, 1.8, 0.1), "dark")

def reactor():
    cyl((0, 0, 0.1), 0.8, 0.2, "dark", 12)
    cyl((0, 0, 1.3), 0.55, 2.2, "white", 12)
    for z in (0.5, 1.3, 2.1): cyl((0, 0, z), 0.6, 0.1, "orange", 12)
    for k in range(6):                                                   # klec
        a = k / 6 * 2 * math.pi
        pipe((math.cos(a) * 0.72, math.sin(a) * 0.72, 0.2), (math.cos(a) * 0.72, math.sin(a) * 0.72, 2.5), 0.04, "grey")
    cyl((0, 0, 2.5), 0.75, 0.1, "grey", 12)
    box((0.56, 0, 1.3), (0.06, 0.36, 1.2), "dark")                      # rám průhledu (jádro svítí ve hře)
    for k in range(3): pipe((0, 0, 2.5), (-0.9 + k * 0.9, -1.2, 3.2), 0.05, "dark")

def o2tank():
    for k, y in enumerate((-0.35, 0, 0.35)):
        cyl((0, y, 1.0), 0.16, 1.8, "white", 10); cyl((0, y, 1.95), 0.1, 0.12, "grey", 8)
        cyl((0, y, 1.3), 0.165, 0.12, "blue", 10)
        pipe((0, y, 2.0), (0, y, 2.2), 0.03, "dark")
    pipe((0, -0.4, 2.2), (0, 0.4, 2.2), 0.04, "dark")
    cyl((0.18, 0.55, 1.4), 0.1, 0.05, "dark", 10, (0, rad(90), 0))       # manometr
    box((0, 0, 0.05), (0.5, 1.1, 0.1), "dark")

def console():
    box((0, 0, 0.45), (0.7, 1.2, 0.9), "grey")
    o = box((0.1, 0, 0.95), (0.6, 1.2, 0.08), "dark"); o.rotation_euler = (0, rad(-20), 0)
    box((-0.15, 0, 1.3), (0.4, 0.7, 0.55), "dark")
    box((0.06, 0, 1.3), (0.02, 0.56, 0.4), "blue")                       # obrazovka
    cyl((0.25, 0.4, 1.0), 0.07, 0.06, "orange", 8, (0, rad(70), 0))      # velké tlačítko
    for k in range(4): box((0.27, -0.4 + k * 0.1, 0.99), (0.04, 0.05, 0.03), "white")

def solar():
    cyl((0, 0, 0.6), 0.05, 1.2, "grey", 8)
    o = box((0, 0, 1.25), (1.0, 2.0, 0.05), "blue"); o.rotation_euler = (0, rad(25), 0)
    for k in range(5): b = box((0, -0.8 + k * 0.4, 1.25), (1.02, 0.02, 0.06), "grey"); b.rotation_euler = (0, rad(25), 0)
    for k in range(3): b = box((-0.33 + k * 0.33, 0, 1.25), (0.02, 2.02, 0.06), "grey"); b.rotation_euler = (0, rad(25), 0)

# --- skafandr: figurína na stojanu, výška 1,85 m, tváří k +X; díly jsou ve stejných souřadnicích
H = dict(hip=0.95, waist=1.1, chest=1.33, neck=1.5)
def locker():
    box((-0.35, 0, 1.15), (0.06, 1.2, 2.3), "grey")
    for y in (-0.6, 0.6): box((0, y, 1.15), (0.7, 0.06, 2.3), "grey")
    box((0, 0, 2.32), (0.76, 1.26, 0.06), "grey")
    box((0, 0, 0.03), (0.76, 1.26, 0.06), "dark")
    box((0.36, 0, 2.2), (0.02, 1.24, 0.12), "orange")
    for k in range(3): box((-0.31, -0.4 + k * 0.4, 1.9), (0.04, 0.06, 0.06), "dark")   # háčky
    cyl((-0.15, 0, 0.5), 0.04, 1.0, "dark", 8)                                        # stojan
def body():
    for s in (-1, 1):
        y = s * 0.11; kn = (0.03, y, 0.5)
        seg((0, y, H["hip"]), kn, 0.11, 0.085, "white", 0.95); seg(kn, (0, y, 0.12), 0.085, 0.07, "white", 0.95)
        box((0.03, y, 0.06), (0.26, 0.12, 0.12), "grey")
    seg((0, 0, H["hip"] - 0.05), (0, 0, H["waist"]), 0.17, 0.16, "white", 0.75, 8)
    seg((0, 0, H["waist"]), (0, 0, H["chest"]), 0.16, 0.24, "white", 0.72, 8)
    seg((0, 0, H["chest"]), (0, 0, H["neck"]), 0.24, 0.16, "white", 0.7, 8)
    seg((0, 0, H["hip"]), (0, 0, H["hip"] + 0.06), 0.18, 0.18, "dark", 0.78, 8)
    box((0.13, 0, H["chest"] - 0.02), (0.02, 0.22, 0.12), "dark"); box((0.145, -0.05, H["chest"] - 0.02), (0.01, 0.05, 0.04), "orange")   # hrudní panel
    for s in (-1, 1):
        a = (0, s * 0.25, H["neck"] - 0.05); e = (0.02, s * 0.3, H["chest"] - 0.22); w = (0.08, s * 0.3, H["hip"] + 0.02)
        seg(a, e, 0.075, 0.065, "white", 0.95); seg(e, w, 0.065, 0.055, "white", 0.95)
        box((w[0] + 0.02, w[1], w[2] - 0.08), (0.1, 0.07, 0.12), "grey")                 # rukavice
    cyl((0, 0, H["neck"] + 0.03), 0.13, 0.06, "grey", 10)                               # krční prstenec
    ico((0, 0, H["neck"] + 0.2), (0.17, 0.16, 0.18), "white", 2)                         # helma (hledí zvlášť)
    box((-0.17, 0, H["chest"] - 0.05), (0.12, 0.32, 0.42), "grey")                      # batoh (držák lahví)
def tank():
    cyl((-0.29, 0, H["chest"] - 0.05), 0.07, 0.5, "white", 8); cyl((-0.29, 0, H["chest"] + 0.22), 0.04, 0.05, "dark", 8)
    cyl((-0.29, 0, H["chest"] - 0.05), 0.072, 0.06, "blue", 8)
def batt():
    box((0.0, 0.2, H["hip"] + 0.02), (0.16, 0.06, 0.14), "dark"); box((0.0, 0.235, H["hip"] + 0.02), (0.12, 0.01, 0.08), "orange")
    pipe((-0.06, 0.22, H["hip"] + 0.09), (-0.18, 0.15, H["chest"] - 0.1), 0.012, "dark")
def boots():
    for s in (-1, 1):
        rbox((0.04, s * 0.11, 0.09), (0.32, 0.15, 0.18), "dark", 0.25, 2)
        box((0.04, s * 0.11, 0.015), (0.34, 0.16, 0.03), "orange")
        cyl((0.0, s * 0.11, 0.22), 0.1, 0.08, "grey", 8)
def visor():
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=1, location=(0.035, 0, H["neck"] + 0.2)); o = bpy.context.object
    o.scale = (0.15, 0.15, 0.13); bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    import bmesh; bm = bmesh.new(); bm.from_mesh(o.data)
    for v in [v for v in bm.verts if v.co.x < 0.0 or abs(v.co.z) > 0.11]: bm.verts.remove(v)   # jen přední část
    bm.to_mesh(o.data); bm.free(); o.location.x += 0.06; paint(o, "white")
def damp():
    for s in (-1, 1):
        ico((0.05, s * 0.11, 0.5), (0.07, 0.08, 0.08), "dark", 1)                 # kolena
        ico((0.03, s * 0.31, H["chest"] - 0.22), (0.06, 0.06, 0.06), "dark", 1)  # lokty
        ico((0.0, s * 0.27, H["neck"] - 0.04), (0.08, 0.08, 0.06), "dark", 1)    # ramena
def armor():
    o = box((0.15, 0, H["chest"] - 0.06), (0.06, 0.4, 0.34), "grey"); jag(o, 0.01, 4)
    box((0.15, 0, H["waist"] + 0.02), (0.05, 0.32, 0.12), "grey")
    for s in (-1, 1):
        o = box((0.0, s * 0.29, H["neck"] - 0.02), (0.22, 0.12, 0.05), "grey"); o.rotation_euler = (s * 0.3, 0, 0)
        box((0.07, s * 0.11, 0.62), (0.05, 0.12, 0.18), "grey")                  # chrániče holení
    box((0.185, 0, H["chest"] - 0.06), (0.01, 0.06, 0.2), "orange")

JOBS = [("Pw_RTG", rtg, 128), ("Pw_Battery", battery, 128), ("Pw_Refinery", refinery, 256), ("Pw_Reactor", reactor, 256), ("Pw_O2Tank", o2tank, 128),
        ("Pw_Console", console, 128), ("Pw_Solar", solar, 64), ("Suit_Locker", locker, 128), ("Suit_Body", body, 256), ("SuitUp_Tank", tank, 64),
        ("SuitUp_Battery", batt, 64), ("SuitUp_Boots", boots, 64), ("SuitUp_Visor", visor, 32), ("SuitUp_Damp", damp, 64), ("SuitUp_Armor", armor, 64)]
PREV = os.environ.get("LUNAR_PREVIEW")
if PREV:
    reset(); objs = []
    lay = {"Pw_RTG": (0, -4), "Pw_Battery": (0, -2.8), "Pw_Refinery": (0, -1), "Pw_Reactor": (0, 1.2), "Pw_O2Tank": (0, 2.8), "Pw_Console": (0, 4.2), "Pw_Solar": (-2, 4.2)}
    for nm, fn, res in JOBS:
        P.clear(); fn(); o = bake_export(nm, 64, False)
        if nm in lay: o.location = (lay[nm][0], lay[nm][1], 0)
        elif nm.startswith("Suit") : o.location = (2.5, 0, 0)
        if nm == "SuitUp_Tank":
            for dy in (-0.15, 0.15):
                c = o.copy(); c.data = o.data; bpy.context.scene.collection.objects.link(c); c.location = (2.5, dy, 0)
    sc = bpy.context.scene
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (9, 2.5, 3.2); cam.rotation_euler = (Vector((0.5, 0, 1.1)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 26
    l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = 3; l.rotation_euler = (rad(50), 0, rad(70)); sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True; sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.resolution_x, sc.render.resolution_y = 1100, 560; sc.cycles.samples = 12; sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    only = os.environ.get("LUNAR_ONLY")
    for nm, fn, res in JOBS:
        if only and nm not in only.split(","): continue
        reset(); fn(); bake_export(nm, res)
