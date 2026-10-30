# Blender: noční pavouk (PS1 styl podle předlohy: slzovitá kápě hlavy se čtyřmi svítícími očima, chobot, kusadla, chapadla,
# zadeček a 8 článkovaných nohou). Tvary jsou "potažené" lofty (kroužky podél křivky), ne kvádry; Gouraud stínování.
# 1 jednotka = 1 m, kouká k +X, Z nahoru, origin těla na zemi pod hrudí. Unreal Y = -Blender y.
# Nohy: tři sdílené články (Spider_SegA/B/C) podél lokální +X s počátkem v kloubu; každá noha = empty Hip_* -> SegA -> SegB -> SegC,
# kolena se ohýbají rotací kolem lokální Y. Stejný řetěz (kyčel, koleno, kotník) pak rozpohybuje C++ bez kostry.
# Textura Art/T_Spider.png z make_spider_atlas.py (vlevo kůže, vpravo chapadla), oči mají vlastní svítící materiál.
# Spuštění: blender -b --python make_spider_blender.py -- <T_Spider.png> <výstup.blend> [náhled_prefix]
import bpy, bmesh, math, os, sys
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
TEX = argv[0] if argv else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "T_Spider.png")
BLEND = argv[1] if len(argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Spider.blend")
SHOT = argv[2] if len(argv) > 2 else ""
SKIN, TENT = (0.0, 0.0, 0.75, 1.0), (0.75, 0.0, 1.0, 1.0)   # oblasti atlasu (x0, y0, x1, y1)

bpy.ops.wm.read_factory_settings(use_empty=True)
scn = bpy.context.scene

# ---------- materiály ----------
img = bpy.data.images.load(TEX)
m_skin = bpy.data.materials.new("M_Spider"); m_skin.use_nodes = True
nt = m_skin.node_tree; bsdf = nt.nodes["Principled BSDF"]
tx = nt.nodes.new("ShaderNodeTexImage"); tx.image = img; tx.interpolation = 'Closest'
nt.links.new(tx.outputs["Color"], bsdf.inputs["Base Color"]); bsdf.inputs["Roughness"].default_value = 0.55
m_eye = bpy.data.materials.new("M_SpiderEye"); m_eye.use_nodes = True
e = m_eye.node_tree.nodes["Principled BSDF"]
e.inputs["Base Color"].default_value = (1.0, 0.8, 0.25, 1)
e.inputs["Emission Color"].default_value = (1.0, 0.78, 0.22, 1); e.inputs["Emission Strength"].default_value = 6.0
m_sock = bpy.data.materials.new("M_SpiderSocket"); m_sock.use_nodes = True
m_sock.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.01, 0.01, 0.012, 1)

def bezier(a, c, b, n):
    a, c, b = Vector(a), Vector(c), Vector(b)
    return [a * (1 - t) ** 2 + c * 2 * t * (1 - t) + b * t * t for t in (i / (n - 1) for i in range(n))]

def loft(name, pts, radii, sides=10, sx=1.0, sz=1.0, region=SKIN, cap0=True, cap1=True, up=Vector((0, 0, 1)), roll=0.0):
    """Potažený tvar: kroužek o `sides` vrcholech v každém bodu `pts` (poloměr `radii`), sx = šířka do boku, sz = do výšky.
    UV: kolem tvaru = osa x oblasti atlasu, podél tvaru = osa y."""
    me = bpy.data.meshes.new(name); bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
    rings = []
    for i, p in enumerate(pts):
        p = Vector(p)
        t = (Vector(pts[min(i + 1, len(pts) - 1)]) - Vector(pts[max(i - 1, 0)])).normalized()
        side = t.cross(up)
        if side.length < 1e-4: side = Vector((0, 1, 0))
        side.normalize(); nrm = side.cross(t).normalized()
        r = radii[i]
        rings.append([bm.verts.new(p + side * math.cos(a) * r * sx + nrm * math.sin(a) * r * sz)
                      for a in (roll + 2 * math.pi * k / sides for k in range(sides))])
    x0, y0, x1, y1 = region
    n = len(pts)
    for i in range(n - 1):
        for k in range(sides):
            f = bm.faces.new((rings[i][k], rings[i][(k + 1) % sides], rings[i + 1][(k + 1) % sides], rings[i + 1][k]))
            for l, (kk, ii) in zip(f.loops, ((k, i), (k + 1, i), (k + 1, i + 1), (k, i + 1))):
                l[uv].uv = (x0 + (x1 - x0) * kk / sides, y0 + (y1 - y0) * ii / (n - 1))
    for cap, ring, ii in ((cap0, rings[0], 0), (cap1, rings[-1], n - 1)):
        if not cap: continue
        c = bm.verts.new(sum((v.co for v in ring), Vector()) / sides)
        for k in range(sides):
            f = bm.faces.new((ring[k], ring[(k + 1) % sides], c) if ii else (ring[(k + 1) % sides], ring[k], c))
            for l in f.loops: l[uv].uv = (x0 + (x1 - x0) * 0.5, y0 + (y1 - y0) * ii / (n - 1))
    bm.normal_update(); bm.to_mesh(me); bm.free()
    for poly in me.polygons: poly.use_smooth = True
    o = bpy.data.objects.new(name, me); scn.collection.objects.link(o)
    o.data.materials.append(m_skin)
    return o

def profile(n, f):
    return [f(i / (n - 1)) for i in range(n)]

parts = []
# ---------- hlava: slzovitá kápě (tupý konec vzadu nahoře, špička dolů dopředu do chobotu) ----------
head_pts = bezier((-0.5, 0, 1.72), (0.62, 0, 1.8), (0.64, 0, 0.78), 18)
def head_r(u):
    if u < 0.3: return 0.62 * math.sin(math.pi / 2 * max(u, 0.02) / 0.3) ** 0.7
    return 0.62 * (1 - (u - 0.3) / 0.7) ** 1.05 + 0.08 * (u - 0.3) / 0.7
head = loft("Spider_Head", head_pts, profile(18, head_r), sides=12, sx=1.05, sz=0.8, cap1=False); parts.append(head)

# chobot (navazuje na špičku kápě a visí skoro k zemi) a dvě kusadla po stranách
parts.append(loft("Spider_Snout", bezier((0.6, 0, 0.86), (0.72, 0, 0.5), (0.68, 0, 0.1), 10),
                  profile(10, lambda u: 0.095 * (1 - u) ** 0.9 + 0.012), sides=8, sx=1.0, sz=0.8))
for s in (1, -1):
    parts.append(loft("Spider_Fang" + ("L" if s > 0 else "R"), bezier((0.52, 0.13 * s, 0.9), (0.68, 0.2 * s, 0.62), (0.66, 0.15 * s, 0.32), 8),
                      profile(8, lambda u: 0.055 * (1 - u) ** 1.1 + 0.006), sides=6, sx=0.8, sz=1.2))
# chapadla pod obličejem (rudohnědá, mírně zvlněná)
for j, (y, l, ph) in enumerate(((-0.17, 0.62, 0.0), (-0.08, 0.72, 1.3), (0.0, 0.5, 2.1), (0.08, 0.7, 0.7), (0.17, 0.6, 2.6), (0.03, 0.82, 1.8))):
    pts = [Vector((0.5 + 0.06 * t + 0.035 * math.sin(ph + t * 6.0), y * (1 + 0.4 * t) + 0.03 * math.cos(ph + t * 5.0), 0.86 - l * t)) for t in (i / 9 for i in range(10))]
    parts.append(loft("Spider_Tentacle%d" % j, pts, profile(10, lambda u: 0.028 * (1 - u) + 0.005), sides=5, region=TENT))

# hruď (kloub nohou) a zadeček (slza s tupým koncem vzadu)
parts.append(loft("Spider_Thorax", bezier((0.38, 0, 1.02), (0.05, 0, 1.06), (-0.32, 0, 1.02), 9),
                  profile(9, lambda u: 0.34 * math.sin(math.pi * (0.04 + 0.92 * u)) ** 0.6), sides=12, sx=1.05, sz=0.75))
parts.append(loft("Spider_Abdomen", bezier((-0.22, 0, 1.0), (-0.7, 0, 1.05), (-1.12, 0, 1.28), 12),
                  profile(12, lambda u: 0.46 * math.sin(math.pi * (0.12 + 0.88 * u) ** 1.25) ** 0.7 + 0.02), sides=12, sx=1.08, sz=0.86))

# spojit tělo do jednoho objektu (origin na zemi pod hrudí)
bpy.ops.object.select_all(action='DESELECT')
for o in parts: o.select_set(True)
bpy.context.view_layer.objects.active = head
bpy.ops.object.join(); body = bpy.context.object; body.name = "Spider_Body"

# oči: paprsek zepředu na kápi, oko kousek zapuštěné (dvě nahoře dál od sebe, dvě níž blíž u sebe)
deps = bpy.context.evaluated_depsgraph_get()
eyes = []
for (y, z, r) in ((0.17, 1.24, 0.048), (-0.17, 1.24, 0.048), (0.08, 1.08, 0.04), (-0.08, 1.08, 0.04)):
    ok, hit, nrm, _ = body.ray_cast(Vector((3.0, y, z)), Vector((-1, 0, 0)))
    if not ok: print("EYE_MISS", y, z); continue
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=r, location=hit - nrm * r * 0.2)
    eo = bpy.context.object; eo.name = "Spider_Eye"; eo.data.materials.append(m_eye)
    for poly in eo.data.polygons: poly.use_smooth = True
    eyes.append(eo)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=r * 1.3, location=hit - nrm * r * 1.2)  # tmavá jamka kolem oka
    so_ = bpy.context.object; so_.data.materials.append(m_sock); eyes.append(so_)
bpy.ops.object.select_all(action='DESELECT')
for o in eyes: o.select_set(True)
bpy.context.view_layer.objects.active = eyes[0]
bpy.ops.object.join(); eyes_o = bpy.context.object; eyes_o.name = "Spider_Eyes"; eyes_o.parent = body

# ---------- nohy ----------
LA, LB, LC = 1.3, 1.5, 0.75
def seg(name, length, rad, sides=6):
    xs = [p for p, _ in rad]
    pts = [(length * x, 0, 0) for x in xs]
    return loft(name, pts, [r * 1.55 for _, r in rad], sides=sides, sx=0.72, sz=1.4, roll=math.pi / sides)
segA = seg("Spider_SegA", LA, [(0, 0.05), (0.03, 0.085), (0.18, 0.11), (0.5, 0.095), (0.85, 0.075), (0.97, 0.07), (1.03, 0.05), (1.06, 0.0)])
segB = seg("Spider_SegB", LB, [(0, 0.045), (0.03, 0.075), (0.15, 0.085), (0.5, 0.068), (0.9, 0.045), (0.98, 0.04), (1.02, 0.03), (1.04, 0.0)])
segC = seg("Spider_SegC", LC, [(0, 0.03), (0.05, 0.045), (0.25, 0.05), (0.6, 0.032), (0.9, 0.012), (1.0, 0.0)], sides=5)
for o in (segA, segB, segC): o.hide_set(True); o.hide_render = True   # sdílené tvary; nohy jsou jejich kopie (linked data)

HIP_C, HIP_R, HIP_Z = Vector((0.05, 0, 0)), 0.3, 1.0
ANK = math.radians(-60)                      # poslední článek míří šikmo dolů ven
def leg(tag, yaw_deg, reach):
    yaw = math.radians(yaw_deg)
    hip = bpy.data.objects.new("Hip_" + tag, None); scn.collection.objects.link(hip)
    hip.empty_display_size = 0.12; hip.parent = body
    hip.location = HIP_C + Vector((math.cos(yaw), math.sin(yaw), 0)) * HIP_R + Vector((0, 0, HIP_Z)); hip.rotation_euler = (0, 0, yaw)
    # rovina nohy: r = ven od kyčle, z = výška; špička na zemi ve vzdálenosti reach, kotník nad ní, koleno nahoře (2kloubové IK)
    ar, az = reach - LC * math.cos(ANK), -LC * math.sin(ANK) - HIP_Z
    d = min(math.hypot(ar, az), LA + LB - 1e-3)
    th_a = math.atan2(az, ar) + math.acos((LA * LA + d * d - LB * LB) / (2 * LA * d))
    kr, kz = LA * math.cos(th_a), LA * math.sin(th_a)
    th_b = math.atan2(az - kz, ar - kr)
    chain, parent = [], hip
    for (src, loc, ang) in ((segA, (0, 0, 0), th_a), (segB, (LA, 0, 0), th_b - th_a), (segC, (LB, 0, 0), ANK - th_b)):
        o = bpy.data.objects.new("%s_%s" % (src.name.replace("Spider_", ""), tag), src.data); scn.collection.objects.link(o)
        o.parent = parent; o.location = loc; o.rotation_euler = (0, -ang, 0)
        chain.append(o); parent = o
    return chain
for side, s in (("L", 1), ("R", -1)):
    for i, (yaw, reach) in enumerate(((38, 2.55), (72, 2.25), (108, 2.2), (145, 2.4))):
        leg("%s%d" % (side, i + 1), yaw * s, reach)

# ---------- uložit ----------
img.pack()
bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(BLEND))
print("BLEND_OK", BLEND, "body faces", len(body.data.polygons), "dims", [round(v, 2) for v in body.dimensions])

# ---------- náhledy (Cycles na CPU, noc na Měsíci) ----------
if SHOT:
    w = bpy.data.worlds.new("Night"); scn.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.004, 0.004, 0.006, 1)
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, 0)); gr = bpy.context.object
    gm = bpy.data.materials.new("Ground"); gm.use_nodes = True
    gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.32, 0.32, 0.33, 1); gr.data.materials.append(gm)
    sun = bpy.data.lights.new("Sun", 'SUN'); sun.energy = 2.2; so = bpy.data.objects.new("Sun", sun); scn.collection.objects.link(so)
    so.rotation_euler = (math.radians(55), 0, math.radians(-35))
    fill = bpy.data.lights.new("Fill", 'SUN'); fill.energy = 0.35; fo = bpy.data.objects.new("Fill", fill); scn.collection.objects.link(fo)
    fo.rotation_euler = (math.radians(70), 0, math.radians(150))
    scn.render.engine = 'CYCLES'; scn.cycles.samples = 24; scn.cycles.device = 'CPU'
    scn.render.resolution_x, scn.render.resolution_y = 640, 360  # PS1: nízké rozlišení, zvětší se bez vyhlazení
    scn.view_settings.view_transform = 'Standard'
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); scn.collection.objects.link(cam); scn.camera = cam
    cam.data.lens = 32
    for tag, loc, look in (("front", (4.2, -2.6, 1.2), (0.2, 0, 0.9)), ("side", (0.4, -6.2, 1.6), (0, 0, 0.9)), ("face", (2.9, -0.8, 1.4), (0.55, 0, 1.05))):
        cam.location = loc
        cam.rotation_euler = (Vector(look) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        scn.render.filepath = SHOT + "_" + tag + ".png"
        bpy.ops.render.render(write_still=True)
        print("SHOT_OK", scn.render.filepath)
