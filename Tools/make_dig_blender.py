# Blender: MAGNET, vrak předchozího zametače (Subnautica styl, hodně zdemolovaný), urna a nálezy. PS1 textury zapečené jako posádka
# (make_crew_blender.py: špinavé barvy + AO, nejbližší pixel). Metry, +X dopředu, origin na zemi.
#   SM_Tool_Magnet   držený magnet: rukojeť v originu, tyč a podkova k +X, CRT ukazatel nahoře, kabel dozadu (T_Tool_Magnet 128)
#   SM_Wreck_Module  nakloněný obytný modul 8 x 4 m: utržený konec +X (vchod), přepážka s dveřmi v x = 0, zadní kajuta
#                    se stolem, kyslíkovou stanicí a vyškrábaným „212“ na stěně (T_Wreck_Module 512, kolize = mesh)
#   SM_Wreck_Ring    utržený kus prstencové chodby (zkroucený čtyřhranný tunel)
#   SM_Wreck_Debris  pole trosek: kontejnery, střepy solárních panelů, nosníky, rozbitá anténa (asi 14 x 10 m)
#   SM_Wreck_Plate   zkroucený plech, který zatarasí dveře přepážky (magnet ho odtáhne)
#   SM_Wreck_Drift   závěj prachu ve vchodu (vysaje se)
#   SM_DataModule    datový modul ZAMETAČ 211;  SM_Urn  urna na prach posádky;  SM_Dig_Box  zakopaný kovový nález
# LUNAR_PREVIEW=<png> vyrenderuje náhled vraku a magnetu.
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
random.seed(211)

def bake_export(name, res=256, save=True):
    """Spojí P, zapeče špinavé barvy + AO do T_<name> a vyexportuje SM_<name>."""
    inv = {v: k for k, v in CELL.items()}
    for o in P:
        cn = inv[tuple(round(x, 2) for x in o.data.uv_layers.active.data[0].uv)]
        o.data.materials.clear(); o.data.materials.append(dirty(cn))
    bpy.ops.object.select_all(action='DESELECT')
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]; bpy.ops.object.join(); o = bpy.context.object; o.name = "SM_" + name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    uv = o.data.uv_layers.new(name="T"); o.data.uv_layers.active = uv
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=rad(60), island_margin=0.02); bpy.ops.object.mode_set(mode='OBJECT')
    img = bpy.data.images.new("T_" + name, res, res)
    for m in o.data.materials:
        t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = img; m.node_tree.nodes.active = t
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 24; sc.render.bake.margin = 2
    sc.render.bake.use_pass_direct = sc.render.bake.use_pass_indirect = False; sc.render.bake.use_pass_color = True
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.bake(type='DIFFUSE')
    import numpy as np
    col = np.array(img.pixels[:]).reshape(-1, 4).copy(); bpy.ops.object.bake(type='AO')
    ao = np.array(img.pixels[:]).reshape(-1, 4)[:, :1]
    if os.environ.get("LUNAR_FLAT"):   # starý vzhled (měkké AO)
        col[:, :3] = np.clip(col[:, :3] * (0.35 + 0.65 * ao) * 1.1, 0, 1)
    else:   # styl Queen's Domain: tvrdě stupňovaný stín v záhybech, světlé hrany, světlo shora (malované do textury)
        tmp = bpy.data.materials.new("PaintPass"); tmp.use_nodes = True; tn = tmp.node_tree; N = tn.nodes
        for x in list(N): N.remove(x)
        outn = N.new("ShaderNodeOutputMaterial"); em = N.new("ShaderNodeEmission"); tn.links.new(em.outputs[0], outn.inputs["Surface"])
        aoi = N.new("ShaderNodeAmbientOcclusion"); aoi.inside = True; aoi.inputs["Distance"].default_value = 0.03; aoi.samples = 16
        geo = N.new("ShaderNodeNewGeometry"); sep = N.new("ShaderNodeSeparateXYZ"); tn.links.new(geo.outputs["Normal"], sep.inputs[0])
        cmb = N.new("ShaderNodeCombineXYZ"); tn.links.new(aoi.outputs["AO"], cmb.inputs[0]); tn.links.new(sep.outputs["Z"], cmb.inputs[1])
        tn.links.new(cmb.outputs[0], em.inputs["Color"])
        ti = N.new("ShaderNodeTexImage"); ti.image = img; N.active = ti
        saved = [sl.material for sl in o.material_slots]
        for sl in o.material_slots: sl.material = tmp
        bpy.ops.object.bake(type='EMIT')
        ex = np.array(img.pixels[:]).reshape(-1, 4)
        for sl, mm in zip(o.material_slots, saved): sl.material = mm
        edge = np.clip((0.97 - ex[:, :1]) / 0.3, 0, 1); top = ex[:, 1:2]
        step = np.where(ao < 0.45, 0.28, np.where(ao < 0.72, 0.62, 1.0))
        col[:, :3] = np.clip(col[:, :3] * step * (0.72 + 0.42 * (top * 0.5 + 0.5)) * 1.12 + edge * 0.32 * (col[:, :3] + 0.2), 0, 1)
    img.pixels[:] = col.ravel()
    o.data.uv_layers.remove(o.data.uv_layers[0])
    show_tex(o, img)
    if save:
        img.filepath_raw = os.path.join(OUT, "T_%s.png" % name); img.file_format = 'PNG'; img.save()
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_%s.fbx" % name), use_selection=True, mesh_smooth_type='FACE')
        print("MODEL_OK", o.name, len(o.data.polygons), [round(v, 2) for v in o.dimensions])
    return o

def jag(o, amp, seed):
    """Pomačká vrcholy (zdemolovaný plech)."""
    r = random.Random(seed)
    for v in o.data.vertices: v.co += Vector((r.uniform(-amp, amp), r.uniform(-amp, amp), r.uniform(-amp, amp)))
    return o

def rot_obj(o, rx=0, ry=0, rz=0):
    o.rotation_euler = (rad(rx), rad(ry), rad(rz)); return o

# ---------------- MAGNET ----------------
def magnet():
    cyl((0.06, 0, 0), 0.028, 0.2, "dark", 8, (0, rad(90), 0))                  # rukojeť
    box((0.0, 0, -0.035), (0.03, 0.05, 0.05), "dark")                           # spoušť
    box((0.1, 0, 0.05), (0.09, 0.07, 0.055), "orange")                          # CRT ukazatel
    box((0.12, 0, 0.05), (0.052, 0.072, 0.04), "dark")
    box((0.145, 0, 0.05), (0.005, 0.05, 0.03), "blue")                           # obrazovka
    cyl((0.4, 0, 0), 0.018, 0.5, "grey", 8, (0, rad(90), 0))                    # tyč
    cyl((0.19, 0, 0), 0.035, 0.04, "orange", 8, (0, rad(90), 0))
    box((0.68, 0, 0), (0.06, 0.26, 0.07), "orange")                              # spojka podkovy
    for y in (-0.12, 0.12):
        box((0.68, y * 0.98, 0.0), (0.062, 0.03, 0.072), "dark")                 # výstražné pruhy
        cyl((0.79, y, 0), 0.05, 0.16, "sand", 10, (0, rad(90), 0))               # měděné cívky
        for k in range(4): cyl((0.725 + k * 0.04, y, 0), 0.054, 0.012, "orange", 10, (0, rad(90), 0))
        box((0.89, y, 0), (0.05, 0.075, 0.075), "grey")                          # póly
    pipe((0.0, 0, -0.02), (-0.12, 0.06, -0.12), 0.012, "dark")                   # kabel do batohu
    pipe((-0.12, 0.06, -0.12), (-0.25, 0.1, -0.1), 0.012, "dark")

# ---------------- VRAK: modul ----------------
R, LEN, CZ = 2.0, 8.0, 2.05
def module():
    n = 12
    for i in range(n):                         # plášť z panelů; nahoře vpravo díra (střecha utržená meteoritem), u vchodu kratší
        a = i / n * 2 * math.pi
        if i in (2, 3): continue
        l0, l1 = -LEN / 2, LEN / 2 - (1.6 if i in (1, 4, 5) else 0.3 if i % 2 else 0.0)
        if i == 1: l0 = 0.8
        y, z = math.cos(a) * R, CZ + math.sin(a) * R
        o = box(((l0 + l1) / 2, y, z), (l1 - l0, 2 * math.pi * R / n * 1.04, 0.09), "white" if i % 3 else "grey")
        o.rotation_euler = (a + math.pi / 2, 0, 0)
        if i in (1, 4): jag(o, 0.06, i)
    for x in (-3.6, -1.5, 1.5, 3.3):           # žebra
        for i in range(n):
            if x > 0 and i in (2, 3): continue
            a = (i + 0.5) / n * 2 * math.pi
            o = box((x, math.cos(a) * (R - 0.08), CZ + math.sin(a) * (R - 0.08)), (0.14, 2 * math.pi * R / n * 1.05, 0.16), "dark"); o.rotation_euler = (a + math.pi / 2, 0, 0)
    cyl((-LEN / 2, 0, CZ), R, 0.12, "grey", 12, (0, rad(90), 0))               # zadní stěna
    box((0, 0, 0.55), (LEN - 0.2, 3.3, 0.12), "dark")                           # podlaha
    for x in range(-3, 4): box((x + 0.5, 0, 0.62), (0.04, 3.2, 0.02), "grey")   # rošt
    # přepážka v x = 0 s dveřmi 1,1 x 2,0 m
    box((0, -1.2, CZ), (0.12, 1.3, 3.9), "grey"); box((0, 1.2, CZ), (0.12, 1.3, 3.9), "grey")
    box((0, 0, 3.4), (0.12, 1.1, 1.3), "grey")
    box((0.07, 0, 2.62), (0.04, 1.3, 0.1), "orange"); box((0.07, -0.6, 1.6), (0.04, 0.1, 2.0), "orange"); box((0.07, 0.6, 1.6), (0.04, 0.1, 2.0), "orange")
    # zadní kajuta: stůl s konzolí (datový modul přijde zvlášť), kyslíková stanice, lůžko, kabely
    box((-2.6, -1.3, 1.05), (1.4, 0.7, 0.08), "grey"); box((-2.6, -1.55, 1.5), (1.3, 0.12, 0.8), "dark"); box((-2.6, -1.5, 1.6), (0.6, 0.04, 0.4), "blue")
    for x in (-3.2, -2.0): box((x, -1.3, 0.8), (0.06, 0.6, 0.5), "dark")
    cyl((-3.5, 1.2, 1.25), 0.28, 1.3, "orange", 10); box((-3.5, 1.2, 1.9), (0.5, 0.5, 0.12), "dark"); box((-3.2, 1.2, 1.3), (0.06, 0.3, 0.4), "white")
    box((-1.4, 1.3, 0.85), (1.9, 0.8, 0.3), "grey"); box((-1.4, 1.3, 1.02), (1.8, 0.7, 0.06), "sand")
    for k in range(5): pipe((-0.5 - k * 0.6, 1.7 - k * 0.08, 3.2), (-0.8 - k * 0.6, 0.9 + k * 0.1, 1.2 + (k % 2) * 0.6), 0.025, "dark")
    # vyškrábané číslo směny 212 na stěně kajuty (vlevo, pod konzolí je tma)
    bpy.ops.object.text_add(location=(-1.0, -1.82, 2.0), rotation=(rad(90), 0, 0)); t = bpy.context.object
    t.data.body = "212"; t.data.size = 0.55; t.data.extrude = 0.015; t.data.align_x = 'CENTER'
    bpy.ops.object.convert(target='MESH'); paint(t, "dark")
    # předek: zkroucené plechy u vchodu
    for k in range(4):
        o = box((3.6 + random.uniform(0, 0.6), random.uniform(-1.6, 1.6), random.uniform(0.6, 3.4)), (0.8, 0.6, 0.06), "white"); o.rotation_euler = (random.uniform(0, 3), random.uniform(0, 3), random.uniform(0, 3)); jag(o, 0.08, 10 + k)

# ---------------- VRAK: kus prstencové chodby ----------------
def ring_piece():
    arc, rr = rad(46), 7.0
    for k in range(6):
        a = -arc / 2 + arc * (k + 0.5) / 6
        cx, cy = math.sin(a) * rr, math.cos(a) * rr - rr
        for side, (oy, oz, sy, sz) in enumerate(((1.1, 1.2, 0.08, 2.3), (-1.1, 1.2, 0.08, 2.3), (0, 2.3, 2.3, 0.08), (0, 0.1, 2.3, 0.08))):
            if k == 5 and side in (0, 2): continue                       # utržený konec
            o = box((cx + math.sin(a) * 0, cy, 0), (rr * arc / 6 * 1.02, sy, sz), "white" if side < 2 else "grey")
            o.location = (cx - math.cos(a) * 0 + math.sin(a) * 0, cy, 0)
            o.location += Vector((math.cos(a) * 0, 0, 0))
            off = Vector((-math.sin(a), math.cos(a), 0)) * 0 + Vector((0, 0, 0))
            o.location = (cx + math.cos(a + math.pi / 2) * 0, cy + oy * math.cos(a), oz); o.location.x += -oy * math.sin(a) * 0
            o.rotation_euler = (0, 0, -a)
            if k >= 4: jag(o, 0.05 * (k - 3), 30 + k * 4 + side)
        o = box((cx, cy, 1.2), (0.16, 2.4, 2.4), "dark"); o.rotation_euler = (0, 0, -a)
        if k == 2: box((cx, cy, 1.2), (0.18, 1.6, 1.8), "grey").rotation_euler = (0, 0, -a)
    for k in range(3): pipe((random.uniform(-2, 2), random.uniform(-1, 0.6), 2.2), (random.uniform(-3, 3), random.uniform(-1, 1), 0.2), 0.03, "dark")

# ---------------- VRAK: pole trosek ----------------
def debris():
    for k, (x, y, rz) in enumerate(((-4, 3, 20), (2.5, -3.5, -35), (5.5, 2.5, 70))):     # kontejnery
        o = box((x, y, 0.55), (2.2, 1.2, 1.2), "orange" if k != 1 else "grey"); o.rotation_euler = (rad(random.uniform(-12, 12)), rad(random.uniform(-8, 8)), rad(rz))
        jag(o, 0.05, 50 + k)
        for j in range(3): b = box((x, y, 0.55), (0.08, 1.25, 1.25), "dark"); b.rotation_euler = o.rotation_euler; b.location += Vector((-0.8 + j * 0.8, 0, 0))
    for k in range(9):                                                                       # střepy solárních panelů
        o = box((random.uniform(-6, 6), random.uniform(-5, 5), 0.08), (random.uniform(0.8, 1.6), random.uniform(0.5, 1.1), 0.04), "blue")
        o.rotation_euler = (rad(random.uniform(-25, 25)), rad(random.uniform(-25, 25)), rad(random.uniform(0, 180)))
        b = box(o.location, (o.scale[0] * 1.02, 0.03, 0.05), "grey"); b.rotation_euler = o.rotation_euler
    for k in range(5):                                                                       # nosníky
        a = Vector((random.uniform(-6, 6), random.uniform(-5, 5), 0.1)); b = a + Vector((random.uniform(-3, 3), random.uniform(-3, 3), random.uniform(0.2, 1.5)))
        limb(a, b, 0.14, "grey")
    cyl((-1.5, -2.5, 0.35), 0.9, 0.12, "white", 12, (rad(60), 0, rad(30)))              # rozbitá anténa
    pipe((-1.5, -2.5, 0.35), (-1.0, -1.6, 1.4), 0.04, "grey")

def plate():
    bpy.ops.mesh.primitive_grid_add(x_subdivisions=6, y_subdivisions=8, size=1, location=(0, 0, 1.05)); o = bpy.context.object
    o.scale = (1.3, 2.1, 1); o.rotation_euler = (rad(90), 0, rad(90)); bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    for v in o.data.vertices: v.co.x += 0.25 * math.sin(v.co.z * 2.2) + 0.12 * (v.co.y ** 2)       # zkroucený
    o.modifiers.new("s", 'SOLIDIFY').thickness = 0.05; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="s")
    paint(o, "grey")
    for z in (0.4, 1.0, 1.6): b = box((0.25 * math.sin(z * 2.2) + 0.03, 0, z), (0.07, 1.25, 0.12), "orange"); b.rotation_euler = (0, 0, 0)

def drift():
    o = ico((0, 0, 0.0), (1.4, 1.9, 1.3), "sand", 3); jag(o, 0.12, 77)
    for v in o.data.vertices:
        if v.co.z < 0: v.co.z *= 0.2

def datamod():
    box((0, 0, 0.04), (0.3, 0.2, 0.08), "dark"); box((0, 0, 0.085), (0.22, 0.14, 0.01), "orange"); box((0.05, 0, 0.092), (0.08, 0.1, 0.004), "white")
    for k in range(3): box((-0.1 + k * 0.03, -0.08, 0.06), (0.012, 0.01, 0.012), "blue")
    box((-0.17, 0, 0.04), (0.05, 0.12, 0.04), "grey")

def urn():
    prof = [(0.0, 0.0), (0.09, 0.0), (0.11, 0.04), (0.13, 0.16), (0.12, 0.26), (0.08, 0.32), (0.085, 0.36), (0.0, 0.36)]
    bm = bmesh.new(); segs = 12
    rings = []
    for (r, z) in prof: rings.append([bm.verts.new((math.cos(k / segs * 2 * math.pi) * r, math.sin(k / segs * 2 * math.pi) * r, z)) for k in range(segs)])
    for a, b in zip(rings, rings[1:]):
        for k in range(segs): bm.faces.new((a[k], a[(k + 1) % segs], b[(k + 1) % segs], b[k]))
    me = bpy.data.meshes.new("urn"); bm.to_mesh(me); o = bpy.data.objects.new("urn", me); bpy.context.scene.collection.objects.link(o)
    paint(o, "grey"); cyl((0, 0, 0.17), 0.132, 0.03, "orange", 12)

def digbox():
    o = cyl((0, 0, 0.12), 0.14, 0.4, "sand", 8, (0, rad(90), 0)); jag(o, 0.02, 5)
    for x in (-0.15, 0.0, 0.15): cyl((x, 0, 0.12), 0.15, 0.03, "dark", 8, (0, rad(90), 0))
    box((0.0, 0, 0.27), (0.12, 0.08, 0.03), "orange")

import bmesh
JOBS = [("Tool_Magnet", magnet, 128), ("Wreck_Module", module, 512), ("Wreck_Ring", ring_piece, 256), ("Wreck_Debris", debris, 512),
        ("Wreck_Plate", plate, 128), ("Wreck_Drift", drift, 128), ("DataModule", datamod, 64), ("Urn", urn, 64), ("Dig_Box", digbox, 64)]
PREV = os.environ.get("LUNAR_PREVIEW")
if PREV:
    reset(); module(); m = bake_export("Wreck_Module", 256, False); m.rotation_euler = (rad(-8), rad(5), 0)
    P.clear(); magnet(); g = bake_export("Tool_Magnet", 128, False); g.scale = (4, 4, 4); g.location = (3, -5.5, 1.5)
    P.clear(); plate(); p = bake_export("Wreck_Plate", 64, False); p.location = (0, 0, 0.3)
    sc = bpy.context.scene
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (11, -9, 6.5); cam.rotation_euler = (Vector((0, -1, 1.6)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 30
    l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = 3; l.rotation_euler = (rad(50), 0, rad(40)); sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True; sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.03, 0.03, 0.04, 1)
    sc.render.resolution_x, sc.render.resolution_y = 960, 600; sc.cycles.samples = 16; sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    only = os.environ.get("LUNAR_ONLY")
    for nm, fn, res in JOBS:
        if only and nm not in only.split(","): continue
        reset(); fn(); bake_export(nm, res)
